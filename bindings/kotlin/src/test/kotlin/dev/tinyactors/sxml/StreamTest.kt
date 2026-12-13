package dev.tinyactors.sxml

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.InputStream
import kotlin.test.assertEquals
import kotlin.test.assertFailsWith
import kotlin.test.assertNull
import kotlin.test.assertSame
import kotlin.test.assertTrue

/*
 * Streamed output and input (D294, D341): output sinks, chunk sources and
 * streamed transformations, by the names and inputs of the JavaScript
 * package's tests. Every case ends with its processor's live allocation
 * count 0.
 *
 * Golden files: bindings/javascript/test/stream.test.ts and
 * bindings/swift/Tests/SxmlTests/StreamTests.swift.
 */

/** A sink that keeps its chunks and what happened to it. */
private class Recorder(private val failAt: Int = 0, private val onWrite: (() -> Unit)? = null) : OutputSink {
    val chunks = ArrayList<ByteArray>()
    val events = ArrayList<String>()
    var abortCause: Throwable? = null

    override fun write(chunk: ByteArray) {
        chunks.add(chunk)
        events.add("write")
        onWrite?.invoke()
        if (chunks.size == failAt) {
            throw DiskFull()
        }
    }

    override fun close() {
        events.add("close")
    }

    override fun abort(cause: Throwable) {
        events.add("abort")
        abortCause = cause
    }

    val text: String
        get() {
            val bytes = ByteArrayOutputStream()
            chunks.forEach { bytes.write(it) }
            return bytes.toByteArray().decodeToString()
        }
}

private class DiskFull : Exception("disk full")

/** An input stream that remembers being closed. */
private class Records(count: Int) : InputStream() {
    private val bytes = ByteArrayInputStream(
        ("<records>" + (0 until count).joinToString("") { "<record id=\"$it\">é</record>" } + "</records>")
            .encodeToByteArray(),
    )
    var isClosed = false

    override fun read(): Int = bytes.read()

    override fun read(buffer: ByteArray, offset: Int, length: Int): Int = bytes.read(buffer, offset, length)

    override fun close() {
        isClosed = true
    }
}

/** Runs body with a fresh processor, then closes it and checks for leaks. */
private fun withStreaming(outputChunkByteCount: Int = 65536, resolver: Resolver? = null, body: (Processor) -> Unit) {
    val processor = Processor(resolver = resolver, outputChunkByteCount = outputChunkByteCount)
    body(processor)
    closeChecked(processor)
}

private const val RESULT_DOCUMENTS = """<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output omit-xml-declaration="yes"/>
  <xsl:template name="xsl:initial-template">
    <main>
      <xsl:for-each select="1 to 3">
        <xsl:result-document href="part{.}.xml" omit-xml-declaration="yes"><part n="{.}">€</part></xsl:result-document>
      </xsl:for-each>
      <xsl:if test="${'$'}fail">
        <xsl:result-document href="bad.xml" method="xml" build-tree="no"><xsl:sequence select="map { 'a': 1 }"/></xsl:result-document>
      </xsl:if>
    </main>
  </xsl:template>
  <xsl:param name="fail" select="false()"/>
</xsl:stylesheet>"""

val streamSuites = listOf(
    describe("output sinks") {
        test("serializeTo writes what serialize returns, a chunk at a time") {
            withStreaming(outputChunkByteCount = 7) { processor ->
                val value = processor.parse("<doc>héllo wörld € 😀 <b n=\"1\">text</b></doc>")
                val options = mapOf("method" to "xml", "omitXmlDeclaration" to true)
                val expected = value.serialize(options)
                val output = Recorder()
                value.serializeTo(options, output)
                assertEquals(expected, output.text)
                assertTrue(output.chunks.size > 1)
                assertTrue(output.chunks.all { it.size <= 7 })
                val adaptive = Recorder()
                processor.serializeTo(value, sink = adaptive)
                assertEquals(value.toString(), adaptive.text)
                value.close()
            }
        }

        test("an XQuery writes its result with its output declarations") {
            withStreaming(outputChunkByteCount = 16) { processor ->
                val query = processor.compileQuery(
                    "declare option output:method \"xml\"; declare option output:indent \"yes\"; <a>{(1 to 50) ! <b>{.}</b>}</a>",
                )
                val expected = query.run()
                val output = Recorder()
                query.runTo(sink = output)
                assertEquals(expected, output.text)
                val again = Recorder()
                query.evaluate().use { query.serializeTo(it, again) }
                assertEquals(expected, again.text)
                query.close()
            }
        }

        test("a sink is closed after the output, and aborted on failure") {
            withStreaming { processor ->
                val value = processor.evaluate("map { \"a\": 1 }")
                val closed = Recorder()
                value.serializeTo(mapOf("method" to "json"), closed)
                assertEquals("close", closed.events.last())
                val aborted = Recorder()
                assertFailsWith<SxmlException> { value.serializeTo(mapOf("method" to "xml"), aborted) }
                assertEquals("abort", aborted.events.last())
                assertTrue(aborted.abortCause!!.message!!.contains("SENR0001"))
                value.close()
            }
        }

        test("an error a sink throws stops the call and is rethrown") {
            withStreaming(outputChunkByteCount = 64) { processor ->
                val value = processor.evaluate("string-join(1 to 1000)")
                val output = Recorder(failAt = 2)
                assertFailsWith<DiskFull> { value.serializeTo(sink = output) }
                assertEquals(2, output.chunks.size)
                // The processor works after it.
                assertTrue(value.toString().isNotEmpty())
                value.close()
            }
        }

        test("a sink must not use its processor") {
            withStreaming { processor ->
                val value = processor.evaluate("\"x\"")
                val output = Recorder(onWrite = { processor.evaluate("1").close() })
                val error = assertFailsWith<IllegalStateException> { value.serializeTo(sink = output) }
                assertTrue(error.message!!.contains("must not use its processor"))
                value.close()
            }
        }

        test("a lambda and an OutputStream are sinks") {
            withStreaming(outputChunkByteCount = 3) { processor ->
                val value = processor.parse("<a>€</a>")
                val chunks = ArrayList<ByteArray>()
                value.serializeTo { chunk -> chunks.add(chunk) }
                assertEquals(value.serialize(), chunks.fold(ByteArray(0)) { all, chunk -> all + chunk }.decodeToString())
                val bytes = ByteArrayOutputStream()
                value.serializeTo(sink = bytes.asOutputSink())
                assertEquals(value.serialize(), bytes.toByteArray().decodeToString())
                value.close()
            }
        }
    },
    describe("streamed transformations") {
        test("the principal result and the result documents go to their sinks") {
            withStreaming(outputChunkByteCount = 4) { processor ->
                val compiled = processor.compileStylesheet(RESULT_DOCUMENTS, baseUri = "file:///out/style.xsl")
                val principal = Recorder()
                val documents = ArrayList<Pair<String, Recorder>>()
                val result = compiled.transform(
                    baseOutputUri = "file:///out/main.xml",
                    output = principal,
                    resultDocumentOutput = { uri -> Recorder().also { documents.add(uri to it) } },
                )
                assertNull(result.output)
                assertEquals("<main/>", principal.text)
                assertEquals(
                    listOf("file:///out/part1.xml", "file:///out/part2.xml", "file:///out/part3.xml"),
                    documents.map { it.first },
                )
                assertEquals("<part n=\"2\">€</part>", documents[1].second.text)
                assertTrue(documents.all { it.second.events.last() == "close" })
                assertTrue(result.resultDocuments.isEmpty())
                compiled.close()
            }
        }

        test("result documents without a sink are gathered as before") {
            withStreaming { processor ->
                val compiled = processor.compileStylesheet(RESULT_DOCUMENTS)
                val result = compiled.transform(
                    baseOutputUri = "file:///out/main.xml",
                    output = Recorder(),
                    resultDocumentOutput = { uri -> if (uri.endsWith("part2.xml")) Recorder() else null },
                )
                assertEquals(listOf("file:///out/part1.xml", "file:///out/part3.xml"), result.resultDocuments.map { it.uri })
                assertEquals(
                    listOf("<part n=\"1\">€</part>", "<part n=\"3\">€</part>"),
                    result.resultDocuments.map { it.output },
                )
                // Without a principal sink, the principal result is the output.
                val other = compiled.transform(baseOutputUri = "file:///out/main.xml", resultDocumentOutput = { null })
                assertEquals("<main/>", other.output)
                assertEquals(3, other.resultDocuments.size)
                compiled.close()
            }
        }

        test("a failed transformation aborts the open document and the principal sink") {
            withStreaming { processor ->
                val compiled = processor.compileStylesheet(RESULT_DOCUMENTS)
                val principal = Recorder()
                val documents = ArrayList<Pair<String, Recorder>>()
                assertFailsWith<SxmlException> {
                    compiled.transform(
                        parameters = mapOf("fail" to true),
                        baseOutputUri = "file:///out/main.xml",
                        output = principal,
                        resultDocumentOutput = { uri -> Recorder().also { documents.add(uri to it) } },
                    )
                }
                assertTrue(documents.take(3).all { it.second.events.last() == "close" })
                assertEquals("file:///out/bad.xml", documents.last().first)
                assertEquals("abort", documents.last().second.events.last())
                assertEquals("abort", principal.events.last())
                compiled.close()
            }
        }

        test("an error a result document's sink throws is rethrown") {
            withStreaming { processor ->
                val compiled = processor.compileStylesheet(RESULT_DOCUMENTS)
                val thrown = DiskFull()
                val principal = Recorder()
                val error = assertFailsWith<DiskFull> {
                    compiled.transform(
                        baseOutputUri = "file:///out/main.xml",
                        output = principal,
                        resultDocumentOutput = { OutputSink { throw thrown } },
                    )
                }
                assertSame(thrown, error)
                assertEquals("abort", principal.events.last())
                compiled.close()
            }
        }
    },
    describe("chunk sources") {
        test("fn:doc reads a document a resolver gives as chunks") {
            val stream = Records(1000)
            withStreaming(resolver = { request ->
                if (request.absoluteUri == "urn:records") Resource.Chunks(stream, chunkByteCount = 997) else null
            }) { processor ->
                processor.evaluate(
                    "count(doc(\"urn:records\")//record), string(doc(\"urn:records\")//record[last()])",
                ).use { value -> assertEquals("1000\n\"é\"", value.toString()) }
            }
            assertTrue(stream.isClosed)
        }

        test("other kinds read the chunks whole") {
            withStreaming(resolver = {
                Resource.Chunks(sequenceOf("a", "€", "b").map { it.encodeToByteArray() })
            }) { processor ->
                processor.evaluate("unparsed-text(\"urn:text\")").use { value ->
                    assertEquals("\"a€b\"", value.toString())
                }
            }
        }

        test("an error reading a chunk source stops the call and is rethrown") {
            val thrown = DiskFull()
            withStreaming(resolver = {
                Resource.Chunks(sequence {
                    yield("<records>".encodeToByteArray())
                    throw thrown
                })
            }) { processor ->
                val error = assertFailsWith<DiskFull> { processor.evaluate("doc(\"urn:records\")").close() }
                assertSame(thrown, error)
            }
        }

        test("a streamed principal source is read as it is parsed") {
            val stream = Records(3000)
            withStreaming(resolver = { request ->
                if (request.absoluteUri == "urn:records") Resource.Chunks(stream, chunkByteCount = 4096) else null
            }) { processor ->
                val compiled = processor.compileStylesheet(
                    """<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
                      <xsl:mode streamable="yes"/>
                      <xsl:output method="text"/>
                      <xsl:template match="/"><xsl:value-of select="count(records/record)"/></xsl:template>
                    </xsl:stylesheet>""",
                )
                assertEquals("3000", compiled.transform(streamedSource = "urn:records").output)
                compiled.close()
            }
            assertTrue(stream.isClosed)
        }
    },
)
