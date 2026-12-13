package dev.tinyactors.sxml

/** A resolved diagnostic reference on a [SchematronFinding]. */
data class SchematronDiagnostic(
    val id: String,
    val text: String,
    val language: String?,
    val role: String?,
)

/** A resolved property reference on a [SchematronFinding]. */
data class SchematronProperty(
    val id: String,
    val text: String,
    val role: String?,
    val scheme: String?,
)

/** One finding from an ISO Schematron validation (`failed-assert`,
 *  `successful-report`, or `fired-rule`). */
data class SchematronFinding(
    val kind: String,
    val patternId: String?,
    val ruleId: String?,
    val id: String?,
    val role: String?,
    val flag: String?,
    val context: String?,
    val test: String?,
    val location: String?,
    val text: String?,
    val diagnostics: List<SchematronDiagnostic>,
    val properties: List<SchematronProperty>,
)

/** The result of validating a document against a compiled [Schematron] schema. */
data class SchematronResult(
    val valid: Boolean,
    val phase: String,
    val findings: List<SchematronFinding>,
    val svrl: String?,
)

/**
 * A compiled ISO Schematron schema (include/sxml/schematron.h), validating
 * many documents. [Processor.compileSchematron] makes it.
 */
class Schematron internal constructor(
    val processor: Processor,
    schematron: CoreSchematron,
    /** The schema's warnings (code "schematron:compatibility"): a
     *  parameter named twice in one pattern instance, a pattern's let read
     *  by another pattern, a rule's let after its assertions. Read as their
     *  authors mean them; each names the clause it deviates from. */
    val warnings: List<SchemaReport> = emptyList(),
) : AutoCloseable {
    val title: String
    val schemaVersion: String
    val schematronEdition: String
    val queryBinding: String
    val phase: String
    private val native = NativeHandle(this, processor, schematron, "schematron")

    init {
        CoreArena().use { arena ->
            val description = arena.allocate(Core.SchematronDescription)
            arena.call(Core.SchematronDescribeFrame) {
                this.schematron = schematron.schematron
                this.description = description.coreAddress
            }
            title = description.title.toByteArray().decodeToString()
            schemaVersion = description.schemaVersion.toByteArray().decodeToString()
            schematronEdition = description.schematronEdition.toByteArray().decodeToString()
            queryBinding = description.queryBinding.toByteArray().decodeToString()
            phase = description.phaseId.toByteArray().decodeToString()
        }
    }

    /** Validates a document or element node of this processor. */
    fun validate(
        node: Value,
        firedRules: Boolean = false,
        svrl: Boolean = false,
    ): SchematronResult = validateInput(node, null, null, firedRules, svrl)

    /** Validates XML text, parsed and validated in one pass. */
    fun validate(
        text: String,
        uri: String? = null,
        firedRules: Boolean = false,
        svrl: Boolean = false,
    ): SchematronResult = validateInput(null, text.encodeToByteArray(), uri, firedRules, svrl)

    /** Validates XML bytes in the encoding they declare. */
    fun validate(
        bytes: ByteArray,
        uri: String? = null,
        firedRules: Boolean = false,
        svrl: Boolean = false,
    ): SchematronResult = validateInput(null, bytes, uri, firedRules, svrl)

    /** Releases the compiled Schematron schema. Idempotent. */
    override fun close() = native.close()

    internal fun schematron(): CoreSchematron = native.get()

    private fun validateInput(
        node: Value?,
        text: ByteArray?,
        uri: String?,
        firedRules: Boolean,
        svrl: Boolean,
    ): SchematronResult = synchronized(processor.state) {
        val state = processor.state
        state.enter()
        val schematron = native.get()
        if (node != null) {
            processor.checkOwn(node)
        }
        state.processor.validateSchematron(schematron, node?.sequence(), text, uri ?: "", firedRules, svrl)
    }
}

/** A compiled Schematron schema. */
internal class CoreSchematron(private val core: CoreProcessor, val schematron: Long) : CoreOwned {
    override fun release() {
        core.memory.call(Core.SchematronDestroyFrame) { schematron = this@CoreSchematron.schematron }
    }
}

internal fun compileSchematronWith(
    processor: Processor,
    text: ByteArray?,
    uri: String?,
    baseUri: String?,
    phase: String?,
    parameters: Map<String, String>,
): Schematron = synchronized(processor.state) {
    val state = processor.state
    state.enter()
    val allReports = ArrayList<SchemaReport>()
    val compiled = runCatching { state.processor.compileSchematron(text, uri ?: "", baseUri ?: "", phase ?: "", parameters, allReports) }
    // A compatibility report is a warning, kept with the schema.
    val (warnings, reports) = allReports.partition { it.code == "schematron:compatibility" }
    val failure = compiled.exceptionOrNull()
    if (failure != null) {
        if (reports.isNotEmpty() && failure is SxmlException) {
            throw SchemaException(failure, reports)
        }
        throw failure
    }
    Schematron(processor, compiled.getOrThrow(), warnings)
}

/** Compiles a Schematron schema from [text], or the document the resolver
 *  delivers for [uri] without text; every compile error goes to [reports],
 *  its code with its prefix (schematron:syntax, err:XPST0003). */
internal fun CoreProcessor.compileSchematron(
    text: ByteArray?,
    uri: String,
    baseUri: String,
    phase: String,
    parameters: Map<String, String>,
    reports: MutableList<SchemaReport>,
): CoreSchematron = calling {
    val (address, elements) = arena.array(Core.SchematronParameter, parameters.size)
    for ((element, parameter) in elements.zip(parameters.entries)) {
        arena.put(element.name, parameter.key)
        arena.put(element.value, parameter.value)
    }
    val slot = arena.allocate(8)
    check(arena.call(Core.SchematronCreateFrame) {
        allocator.copyFrom(this@compileSchematron.allocator)
        configuration = arena.allocate(Core.SchematronConfiguration).apply {
            processor = this@compileSchematron.processor
            if (text != null) {
                documentSource = CoreEnum.SchematronDocumentSource.TEXT
                arena.put(documentText, text)
            } else {
                documentSource = CoreEnum.SchematronDocumentSource.RESOLVED
            }
            arena.put(documentUri, uri)
            arena.put(this.baseUri, baseUri)
            arena.put(phaseId, phase)
            this.parameters.parameters = address
            this.parameters.parameterCount = parameters.size.toLong()
            reportSink.copyFrom(reportSink(this@calling, reports, true))
            errorRecord = record.coreAddress
        }.coreAddress
        schematron = slot.address
    }.returned)
    CoreSchematron(this@compileSchematron, slot.buffer.getLong(0))
}

/** The kinds of finding, as [SchematronFinding.kind] names them. */
private val findingKinds = listOf("failed-assert", "successful-report", "fired-rule")

/**
 * Validates [node], or [text] parsed with the processor's location policy,
 * and returns every finding, whether the node is valid, the phase and, with
 * [svrl], the reports as one SVRL document.
 */
internal fun CoreProcessor.validateSchematron(
    schematron: CoreSchematron,
    node: Core.Sequence?,
    text: ByteArray?,
    documentUri: String,
    firedRules: Boolean,
    svrl: Boolean,
): SchematronResult = calling {
    val item = arena.allocate(Core.Item)
    if (node != null) {
        check(arena.call(Core.SequenceGetItemFrame) {
            sequence.copyFrom(node)
            this.item = item.coreAddress
        }.returned)
    } else {
        check(arena.call(Core.ProcessorParseDocumentFrame) {
            processor = this@validateSchematron.processor
            request = arena.allocate(Core.XmlParseRequest).apply {
                arena.put(input, text ?: ByteArray(0))
                arena.put(sourceName, documentUri)
                arena.put(this.documentUri, documentUri)
                arena.put(baseUri, documentUri)
                diagnostic = record.diagnostic.coreAddress
            }.coreAddress
            documentNode = item.coreAddress
        }.returned)
    }
    try {
        val findings = ArrayList<SchematronFinding>()
        val sink = CoreTarget(arena, CoreCallbacks { _, address ->
            val frame = Core.SchematronReportSinkOperationsReceiveFrame.of(address)
            val report = Core.SchematronReport.of(frame.report)
            frame.returned = callback { findings.add(schematronFinding(report)) }
        })
        closing(sink)
        val svrlBytes = java.io.ByteArrayOutputStream()
        val outcome = arena.allocate(Core.SchematronOutcome)
        streaming(arena, svrlBytes::write) { stream ->
            check(arena.call(Core.SchematronValidateNodeFrame) {
                this.schematron = schematron.schematron
                request = arena.allocate(Core.SchematronValidationRequest).apply {
                    this.node.copyFrom(item)
                    reportSink.state = sink.address
                    reportSink.operations = Native.coreOperations(CoreOperations.SCHEMATRON_REPORT_SINK)
                    if (svrl) svrlOutputStream.copyFrom(stream)
                    errorRecord = record.coreAddress
                    reportsFiredRules = firedRules
                }.coreAddress
                this.outcome = outcome.coreAddress
            }.returned)
        }
        SchematronResult(
            valid = outcome.errorFindingCount == 0L,
            phase = outcome.phaseId.toByteArray().decodeToString(),
            findings = findings,
            svrl = if (svrl) svrlBytes.toByteArray().decodeToString() else null,
        )
    } finally {
        if (node == null) arena.call(Core.ItemReleaseFrame) { this.item.copyFrom(item) }
    }
}

/** Copy the report's borrowed views before returning from the sink. */
private fun schematronFinding(report: Core.SchematronReport): SchematronFinding {
    fun text(view: Core.ByteView) = view.toByteArray().decodeToString()
    return SchematronFinding(
        kind = findingKinds[report.reportKind % 3],
        patternId = text(report.patternId),
        ruleId = text(report.ruleId).ifEmpty { null },
        id = text(report.id),
        role = text(report.role),
        flag = text(report.flag),
        context = text(report.contextText),
        test = text(report.testText),
        location = text(report.nodePath),
        text = text(report.message),
        diagnostics = (0 until report.diagnostics.diagnosticCount).map { index ->
            val diagnostic = Core.SchematronDiagnostic.of(report.diagnostics.diagnostics, index)
            SchematronDiagnostic(
                id = text(diagnostic.diagnosticId), text = text(diagnostic.text),
                language = text(diagnostic.language), role = text(diagnostic.role).ifEmpty { null },
            )
        },
        properties = (0 until report.properties.propertyCount).map { index ->
            val property = Core.SchematronProperty.of(report.properties.properties, index)
            SchematronProperty(id = text(property.propertyId), text = text(property.text), role = text(property.role), scheme = text(property.scheme))
        },
    )
}

internal object MinimalJson {
    fun parse(text: String): Any? {
        val reader = Reader(text)
        val value = reader.readValue()
        reader.skipWhitespace()
        require(reader.index == text.length) { "trailing JSON characters at ${reader.index}" }
        return value
    }

    private class Reader(private val text: String) {
        var index = 0

        fun skipWhitespace() {
            while (index < text.length && text[index] in " \t\r\n") {
                index += 1
            }
        }

        fun readValue(): Any? {
            skipWhitespace()
            require(index < text.length) { "unexpected end of JSON" }
            return when (text[index]) {
                '{' -> readObject()
                '[' -> readArray()
                '"' -> readString()
                't' -> readLiteral("true", true)
                'f' -> readLiteral("false", false)
                'n' -> readLiteral("null", null)
                else -> readNumber()
            }
        }

        private fun readObject(): Map<String, Any?> {
            index += 1 // '{'
            val map = LinkedHashMap<String, Any?>()
            skipWhitespace()
            if (index < text.length && text[index] == '}') {
                index += 1
                return map
            }
            while (true) {
                skipWhitespace()
                val key = readString()
                skipWhitespace()
                require(index < text.length && text[index] == ':') { "expected ':' at $index" }
                index += 1
                map[key] = readValue()
                skipWhitespace()
                require(index < text.length) { "unterminated object" }
                when (text[index]) {
                    ',' -> index += 1
                    '}' -> {
                        index += 1
                        return map
                    }
                    else -> throw IllegalArgumentException("expected ',' or '}' at $index")
                }
            }
        }

        private fun readArray(): List<Any?> {
            index += 1 // '['
            val list = ArrayList<Any?>()
            skipWhitespace()
            if (index < text.length && text[index] == ']') {
                index += 1
                return list
            }
            while (true) {
                list.add(readValue())
                skipWhitespace()
                require(index < text.length) { "unterminated array" }
                when (text[index]) {
                    ',' -> index += 1
                    ']' -> {
                        index += 1
                        return list
                    }
                    else -> throw IllegalArgumentException("expected ',' or ']' at $index")
                }
            }
        }

        private fun readString(): String {
            require(text[index] == '"') { "expected '\"' at $index" }
            index += 1
            val out = StringBuilder()
            while (index < text.length) {
                val ch = text[index]
                index += 1
                when (ch) {
                    '"' -> return out.toString()
                    '\\' -> {
                        require(index < text.length) { "unterminated escape" }
                        val esc = text[index]
                        index += 1
                        when (esc) {
                            '"', '\\', '/' -> out.append(esc)
                            'b' -> out.append('\b')
                            'f' -> out.append('\u000C')
                            'n' -> out.append('\n')
                            'r' -> out.append('\r')
                            't' -> out.append('\t')
                            'u' -> {
                                require(index + 4 <= text.length) { "short \\u escape" }
                                out.append(text.substring(index, index + 4).toInt(16).toChar())
                                index += 4
                            }
                            else -> throw IllegalArgumentException("invalid escape \\$esc")
                        }
                    }
                    else -> out.append(ch)
                }
            }
            throw IllegalArgumentException("unterminated string")
        }

        private fun readLiteral(literal: String, value: Any?): Any? {
            require(text.startsWith(literal, index)) { "expected $literal at $index" }
            index += literal.length
            return value
        }

        private fun readNumber(): Number {
            val start = index
            if (index < text.length && text[index] == '-') index += 1
            while (index < text.length && text[index] in '0'..'9') index += 1
            var isFloat = false
            if (index < text.length && text[index] == '.') {
                isFloat = true
                index += 1
                while (index < text.length && text[index] in '0'..'9') index += 1
            }
            if (index < text.length && (text[index] == 'e' || text[index] == 'E')) {
                isFloat = true
                index += 1
                if (index < text.length && (text[index] == '+' || text[index] == '-')) index += 1
                while (index < text.length && text[index] in '0'..'9') index += 1
            }
            val raw = text.substring(start, index)
            return if (isFloat) raw.toDouble() else raw.toLong()
        }
    }
}
