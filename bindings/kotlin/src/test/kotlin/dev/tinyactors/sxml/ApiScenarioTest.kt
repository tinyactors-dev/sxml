package dev.tinyactors.sxml

import java.io.File
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertNotNull
import kotlin.test.assertTrue
import kotlin.test.fail

/*
 * Cross-language host API contract and scenario tests driven by
 * bindings/host/api.json, plus Kotlin tests for EXI, Schematron,
 * SourceLocationPolicy, and stepLimit.
 */

@Suppress("UNCHECKED_CAST")
private fun loadApiJson(): Map<String, Any?> {
    val text = File(sourceDirectory, "bindings/host/api.json").readText()
    return MinimalJson.parse(text) as Map<String, Any?>
}

@Suppress("UNCHECKED_CAST")
private val sharedScenarios: List<Map<String, Any?>> = loadApiJson()["scenarios"] as List<Map<String, Any?>>

// The fields of api.json's scenarios this runner acts on. A scenario with any
// other field fails, so a field the runner would ignore cannot pass unseen.
private val handledFields = setOf(
    "id", "summary", "features", "documents", "documents[].uri", "documents[].text",
    "resources", "resources[].kind", "resources[].uri", "resources[].text",
    "step", "step.kind", "step.text", "step.baseUri", "step.mode", "step.alignment",
    "step.entrypointUri", "step.entrypointLanguage", "step.entryUri", "step.entries",
    "step.entries[].path", "step.entries[].uri", "step.entries[].kind",
    "step.entries[].encoding", "step.entries[].text",
    "expect", "expect.status", "expect.code", "expect.output", "expect.validity", "expect.valid",
    "expectedFailures",
)

private fun fieldsOf(value: Any?, path: String): List<String> = when {
    value is List<*> -> value.flatMap { fieldsOf(it, "$path[]") }
    value is Map<*, *> && path != "expectedFailures" -> value.entries.flatMap { (key, child) ->
        val field = if (path.isEmpty()) "$key" else "$path.$key"
        listOf(field) + fieldsOf(child, field)
    }
    else -> emptyList()
}

/** Runs a scenario; one api.xml marks as failing in Kotlin must fail. */
private fun expecting(scenario: Map<String, Any?>, run: () -> Unit) {
    val id = scenario["id"] as String
    val reason = (scenario["expectedFailures"] as? Map<*, *>)?.get("kotlin") as? String
    val unhandled = fieldsOf(scenario, "").toSortedSet() - handledFields
    val all = {
        if (unhandled.isNotEmpty()) fail("the runner does not handle ${unhandled.joinToString()}")
        run()
    }
    if (reason == null) {
        all()
        return
    }
    try {
        all()
    } catch (failure: Throwable) {
        println("# expected failure ($reason): ${failure.message?.lineSequence()?.first()}")
        return
    }
    fail("$id passes now: remove its <expected-failure binding=\"kotlin\"> ($reason) from bindings/host/api.xml")
}

val apiScenarioSuites: List<TestSuite> = listOf(
    describe("host API contract and scenarios") {
        test("ResourceKind matches every sxml_resource_kind in api.json") {
            val spec = loadApiJson()
            @Suppress("UNCHECKED_CAST")
            val enums = spec["enums"] as Map<String, Map<String, Any?>>
            @Suppress("UNCHECKED_CAST")
            val entries = enums["sxml_resource_kind"]!!["values"] as List<Map<String, Any?>>
            val expected = entries.map { it["label"] as String }
            assertEquals(expected, ResourceKind.entries.map { it.name.lowercase().replace('_', '-') })
            assertTrue(ResourceKind.entries.contains(ResourceKind.FULL_TEXT_STOP_WORDS))
            assertTrue(ResourceKind.entries.contains(ResourceKind.FULL_TEXT_THESAURUS))
            assertTrue(ResourceKind.entries.contains(ResourceKind.EXI_SCHEMA))
        }

        test("loads the shared scenarios of bindings/host/api.json") {
            assertTrue(sharedScenarios.size >= 13)
        }

        for (scenario in sharedScenarios) {
            test("executes shared scenario ${scenario["id"]}") { expecting(scenario) {
                val id = scenario["id"] as String
                @Suppress("UNCHECKED_CAST")
                val features = (scenario["features"] as List<String>)
                @Suppress("UNCHECKED_CAST")
                val documents = scenario["documents"] as List<Map<String, Any?>>
                @Suppress("UNCHECKED_CAST")
                val resources = scenario["resources"] as List<Map<String, Any?>>
                @Suppress("UNCHECKED_CAST")
                val step = scenario["step"] as Map<String, Any?>
                @Suppress("UNCHECKED_CAST")
                val expect = scenario["expect"] as Map<String, Any?>

                val resourceMap = HashMap<String, String>()
                for (res in resources) {
                    resourceMap["${res["kind"]}\u0000${res["uri"]}"] = res["text"] as String
                }
                val featureSet = if (features.isEmpty()) null else features.toSet()

                Processor(
                    resolver = Resolver { request ->
                        val kindLabel = request.kind.name.lowercase().replace('_', '-')
                        resourceMap["$kindLabel\u0000${request.absoluteUri}"]?.let { Resource.Text(it) }
                    },
                    features = featureSet,
                ).use { processor ->
                    val docs = documents.map { processor.parse(it["text"] as String, uri = it["uri"] as String) }
                    val context = docs.firstOrNull()
                    val expectOk = expect["status"] == "SXML_STATUS_OK"

                    fun runStep() {
                        when (val kind = step["kind"] as String) {
                            "xpath" -> {
                                processor.evaluate(step["text"] as String, context = context).use { value ->
                                    val expected = expect["output"] as? String
                                    if (expected != null) {
                                        assertEquals(expected, value.serialize(mapOf("method" to "text")), "scenario $id")
                                    }
                                }
                            }
                            "xquery" -> {
                                processor.compileQuery(
                                    step["text"] as String,
                                    baseUri = step["baseUri"] as? String,
                                ).use { query ->
                                    query.evaluate(context = context).use { value ->
                                        val expected = expect["output"] as? String
                                        if (expected != null) {
                                            assertEquals(expected, query.serialize(value), "scenario $id")
                                        }
                                    }
                                }
                            }
                            "transform" -> {
                                processor.compileStylesheet(step["text"] as String).use { stylesheet ->
                                    stylesheet.transform(source = context).use { result ->
                                        val expected = expect["output"] as? String
                                        if (expected != null) {
                                            assertEquals(expected, result.output, "scenario $id")
                                        }
                                    }
                                }
                            }
                            "validate" -> {
                                processor.compileSchema(step["text"] as String).use { schema ->
                                    val mode = if (step["mode"] == "lax") ValidationMode.LAX else ValidationMode.STRICT
                                    val doc = assertNotNull(context, "scenario $id needs context doc")
                                    schema.validate(doc, mode = mode).use { result ->
                                        val expected = expect["validity"] as? String
                                        if (expected != null) {
                                            val actual = result.validity.name.lowercase().replace('_', '-')
                                            assertEquals(expected, actual, "scenario $id")
                                        }
                                    }
                                }
                            }
                            "schematron" -> {
                                processor.compileSchematron(step["text"] as String).use { sch ->
                                    val doc = assertNotNull(context, "scenario $id needs context doc")
                                    val result = sch.validate(doc)
                                    val expected = expect["valid"] as? Boolean
                                    if (expected != null) {
                                        assertEquals(expected, result.valid, "scenario $id")
                                    }
                                }
                            }
                            "exi-roundtrip" -> {
                                val doc = assertNotNull(context, "scenario $id needs context doc")
                                val alignment = when (step["alignment"] as? String) {
                                    "byte-alignment" -> ExiAlignment.BYTE_ALIGNMENT
                                    "pre-compression" -> ExiAlignment.PRE_COMPRESSION
                                    "compression" -> ExiAlignment.COMPRESSION
                                    else -> ExiAlignment.BIT_PACKED
                                }
                                val encoded = processor.encodeExi(doc, ExiOptions(alignment = alignment))
                                processor.parseExi(encoded).use { decoded ->
                                    val expected = expect["output"] as? String
                                    if (expected != null) {
                                        val out = decoded.serialize(
                                            mapOf("method" to "xml", "omit-xml-declaration" to true),
                                        )
                                        assertEquals(expected, out, "scenario $id")
                                    }
                                }
                            }
                            "bundle-run" -> {
                                @Suppress("UNCHECKED_CAST")
                                val rawEntries = (step["entries"] as? List<Map<String, Any?>>).orEmpty()
                                val entries = rawEntries.map { entry ->
                                    val kindName = (entry["kind"] as String).uppercase().replace('-', '_')
                                    val encodingName =
                                        ((entry["encoding"] as? String) ?: "raw").uppercase().replace('-', '_')
                                    BundleWriteEntry(
                                        path = entry["path"] as String,
                                        uri = entry["uri"] as String,
                                        kind = BundleEntryKind.valueOf(kindName),
                                        encoding = BundleEntryEncoding.valueOf(encodingName),
                                        text = entry["text"] as String,
                                    )
                                }
                                val epLangName =
                                    ((step["entrypointLanguage"] as? String) ?: "none").uppercase().replace('-', '_')
                                val archive = processor.writeBundle(
                                    BundleWriteRequest(
                                        entrypointUri = (step["entrypointUri"] as? String) ?: "",
                                        entrypointLanguage = ProgramLanguage.valueOf(epLangName),
                                        entries = entries,
                                    ),
                                )
                                processor.runBundle(
                                    archive,
                                    entryUri = step["entryUri"] as? String,
                                    context = context,
                                ).use { value ->
                                    val expected = expect["output"] as? String
                                    if (expected != null) {
                                        assertEquals(expected, value.serialize(), "scenario $id")
                                    }
                                }
                            }
                            else -> fail("unexpected scenario step kind $kind")
                        }
                    }

                    if (expectOk) {
                        runStep()
                    } else {
                        try {
                            runStep()
                            fail("expected failure for scenario $id")
                        } catch (error: SxmlException) {
                            val expectedStatus = (expect["status"] as String).removePrefix("SXML_STATUS_")
                            assertEquals(expectedStatus, error.status.name, "scenario $id")
                            val code = expect["code"] as? String
                            if (code != null) {
                                assertEquals(code, error.code, "scenario $id")
                            }
                        }
                    }
                    for (doc in docs) {
                        doc.close()
                    }
                }
            } }
        }

        test("Schematron describes metadata, reports findings, and writes SVRL") {
            Processor(locations = SourceLocationPolicy.ALWAYS).use { processor ->
                val schemaText = """
                    <sch:schema xmlns:sch="http://purl.oclc.org/dsdl/schematron"
                                schemaVersion="1.2" queryBinding="xslt3">
                      <sch:title>Invoice checks</sch:title>
                      <sch:pattern id="totals">
                        <sch:rule context="invoice">
                          <sch:assert test="xs:integer(@total) = sum(line/@amount)" id="sum-check">Total mismatch</sch:assert>
                        </sch:rule>
                      </sch:pattern>
                    </sch:schema>
                """.trimIndent()
                processor.compileSchematron(schemaText).use { sch ->
                    assertEquals("Invoice checks", sch.title)
                    assertEquals("1.2", sch.schemaVersion)
                    val bad = sch.validate(
                        "<invoice total='10'><line amount='3'/></invoice>",
                        uri = "urn:inv.xml",
                        firedRules = true,
                        svrl = true,
                    )
                    assertFalse(bad.valid)
                    assertTrue(bad.findings.any { it.kind == "failed-assert" && it.id == "sum-check" })
                    assertTrue(bad.findings.any { it.kind == "fired-rule" })
                    assertTrue(bad.svrl?.contains("failed-assert") == true)
                }
            }
        }

        test("Processor stepLimit stops runaway evaluations with LIMIT_EXCEEDED") {
            Processor(stepLimit = 50).use { processor ->
                try {
                    processor.evaluate("for \$i in 1 to 1000 return \$i + 1")
                    fail("expected stepLimit to abort evaluation")
                } catch (error: SxmlException) {
                    assertEquals(Status.LIMIT_EXCEEDED, error.status)
                }
            }
        }

        test("Processor locations controls whether validation reports carry line numbers") {
            val schemaText = """
                <xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
                  <xs:element name="root" type="xs:integer"/>
                </xs:schema>
            """.trimIndent()
            val xml = "\n<root>bad</root>"
            Processor(locations = SourceLocationPolicy.ALWAYS).use { withLoc ->
                withLoc.compileSchema(schemaText).use { schema ->
                    withLoc.parse(xml, uri = "urn:loc.xml").use { doc ->
                        schema.validate(doc).use { res ->
                            assertEquals(Validity.INVALID, res.validity)
                            assertEquals(2, res.reports.first().lineNumber)
                        }
                    }
                }
            }
            Processor(locations = SourceLocationPolicy.NEVER).use { withoutLoc ->
                withoutLoc.compileSchema(schemaText).use { schema ->
                    withoutLoc.parse(xml, uri = "urn:loc.xml").use { doc ->
                        schema.validate(doc).use { res ->
                            assertEquals(Validity.INVALID, res.validity)
                            assertEquals(0, res.reports.first().lineNumber)
                        }
                    }
                }
            }
        }
    },
)
