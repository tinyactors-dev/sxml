// Tests of streamed output and input in the Swift package (D294, D341):
// output sinks, chunk sources, and streamed transformations, by the names
// and inputs of the JavaScript package's tests. Golden:
// bindings/javascript/test/stream.test.ts.
import Foundation
import Testing

@testable import Sxml

/// A sink that keeps its chunks and what happened to it.
final class Recorder: OutputSink {
    var chunks: [[UInt8]] = []
    var events: [String] = []
    var abortReason: (any Error)?
    var failAt: Int?
    var onWrite: (() throws -> Void)?

    func write(_ chunk: [UInt8]) throws {
        chunks.append(chunk)
        events.append("write")
        try onWrite?()
        if chunks.count == failAt {
            throw StreamTestError.diskFull
        }
    }

    func close() throws {
        events.append("close")
    }

    func abort(_ error: any Error) {
        events.append("abort")
        abortReason = error
    }

    var text: String { String(decoding: chunks.flatMap { $0 }, as: UTF8.self) }
}

enum StreamTestError: Error {
    case diskFull
}

/// count records, a chunk of 500 at a time, behind an InputStream.
func records(_ count: Int) -> InputStream {
    var text = "<records>"
    for index in 0..<count {
        text += "<record id=\"\(index)\">é</record>"
    }
    text += "</records>"
    return InputStream(data: Data(text.utf8))
}

@Suite("output sinks")
struct OutputSinkTests {
    @Test("serializeTo writes what serialize returns, a chunk at a time")
    func serializeTo() throws {
        try withProcessor(outputChunkByteCount: 7) { processor in
            let value = try processor.parse("<doc>héllo wörld € 😀 <b n=\"1\">text</b></doc>")
            let options: [String: (any XdmInput)?] = ["method": "xml", "omitXmlDeclaration": true]
            let expected = try value.serialize(options)
            let output = Recorder()
            try value.serialize(options, to: output)
            #expect(output.text == expected)
            #expect(output.chunks.count > 1)
            #expect(output.chunks.allSatisfy { $0.count <= 7 })
            let adaptive = Recorder()
            try processor.serialize(value, to: adaptive)
            #expect(adaptive.text == value.description)
        }
    }

    @Test("an XQuery writes its result with its output declarations")
    func xqueryRunTo() throws {
        try withProcessor(outputChunkByteCount: 16) { processor in
            let query = try processor.compileQuery(
                "declare option output:method \"xml\"; declare option output:indent \"yes\"; <a>{(1 to 50) ! <b>{.}</b>}</a>")
            let expected = try query.run()
            let output = Recorder()
            try query.run(to: output)
            #expect(output.text == expected)
            let again = Recorder()
            try query.serialize(try query.evaluate(), to: again)
            #expect(again.text == expected)
        }
    }

    @Test("a sink is closed after the output, and aborted on failure")
    func closeAndAbort() throws {
        try withProcessor { processor in
            let value = try processor.evaluate("map { \"a\": 1 }")
            let closed = Recorder()
            try value.serialize(["method": "json"], to: closed)
            #expect(closed.events.last == "close")
            let aborted = Recorder()
            #expect(throws: SxmlError.self) { try value.serialize(["method": "xml"], to: aborted) }
            #expect(aborted.events.last == "abort")
            #expect(errorText(aborted.abortReason).contains("SENR0001"))
        }
    }

    @Test("an error a sink throws stops the call and is rethrown")
    func sinkThrows() throws {
        try withProcessor(outputChunkByteCount: 64) { processor in
            let value = try processor.evaluate("string-join(1 to 1000)")
            let output = Recorder()
            output.failAt = 2
            #expect(throws: StreamTestError.diskFull) { try value.serialize(to: output) }
            #expect(output.chunks.count == 2)
            // The processor works after it.
            #expect(!value.description.isEmpty)
        }
    }

    @Test("a sink must not use its processor")
    func sinkUsesProcessor() throws {
        try withProcessor { processor in
            let value = try processor.evaluate("\"x\"")
            let output = Recorder()
            output.onWrite = { _ = try processor.evaluate("1") }
            #expect(throws: SxmlUsageError.resolverUsesProcessor) { try value.serialize(to: output) }
        }
    }
}

@Suite("streamed transformations")
struct StreamedTransformTests {
    let stylesheet = """
        <xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
          <xsl:output omit-xml-declaration="yes"/>
          <xsl:template name="xsl:initial-template">
            <main>
              <xsl:for-each select="1 to 3">
                <xsl:result-document href="part{.}.xml" omit-xml-declaration="yes"><part n="{.}">€</part></xsl:result-document>
              </xsl:for-each>
              <xsl:if test="$fail">
                <xsl:result-document href="bad.xml" method="xml" build-tree="no"><xsl:sequence select="map { 'a': 1 }"/></xsl:result-document>
              </xsl:if>
            </main>
          </xsl:template>
          <xsl:param name="fail" select="false()"/>
        </xsl:stylesheet>
        """

    @Test("the principal result and the result documents go to their sinks")
    func sinks() throws {
        try withProcessor(outputChunkByteCount: 4) { processor in
            let compiled = try processor.compileStylesheet(stylesheet, baseURI: "file:///out/style.xsl")
            let principal = Recorder()
            var documents: [(String, Recorder)] = []
            let result = try compiled.transform(
                baseOutputURI: "file:///out/main.xml", output: principal,
                resultDocumentOutput: { uri in
                    let sink = Recorder()
                    documents.append((uri, sink))
                    return sink
                })
            #expect(result.output == nil)
            #expect(principal.text == "<main/>")
            #expect(documents.map(\.0) == ["file:///out/part1.xml", "file:///out/part2.xml", "file:///out/part3.xml"])
            #expect(documents[1].1.text == "<part n=\"2\">€</part>")
            #expect(documents.allSatisfy { $0.1.events.last == "close" })
            #expect(result.resultDocuments.isEmpty)
        }
    }

    @Test("result documents without a sink are gathered as before")
    func gathered() throws {
        try withProcessor { processor in
            let compiled = try processor.compileStylesheet(stylesheet)
            let result = try compiled.transform(
                baseOutputURI: "file:///out/main.xml", output: Recorder(),
                resultDocumentOutput: { uri in uri.hasSuffix("part2.xml") ? Recorder() : nil })
            #expect(result.resultDocuments.map(\.uri) == ["file:///out/part1.xml", "file:///out/part3.xml"])
            #expect(result.resultDocuments.map(\.output) == ["<part n=\"1\">€</part>", "<part n=\"3\">€</part>"])
            // Without a principal sink, the principal result is the output.
            let other = try compiled.transform(
                baseOutputURI: "file:///out/main.xml", resultDocumentOutput: { _ in nil })
            #expect(other.output == "<main/>")
            #expect(other.resultDocuments.count == 3)
        }
    }

    @Test("a failed transformation aborts the open document and the principal sink")
    func failure() throws {
        try withProcessor { processor in
            let compiled = try processor.compileStylesheet(stylesheet)
            let principal = Recorder()
            var documents: [(String, Recorder)] = []
            #expect(throws: SxmlError.self) {
                try compiled.transform(
                    parameters: ["fail": true], baseOutputURI: "file:///out/main.xml", output: principal,
                    resultDocumentOutput: { uri in
                        let sink = Recorder()
                        documents.append((uri, sink))
                        return sink
                    })
            }
            #expect(documents.prefix(3).allSatisfy { $0.1.events.last == "close" })
            #expect(documents.last?.0 == "file:///out/bad.xml")
            #expect(documents.last?.1.events.last == "abort")
            #expect(principal.events.last == "abort")
        }
    }
}

@Suite("chunk sources")
struct ChunkSourceTests {
    @Test("fn:doc reads a document a resolver gives as chunks")
    func fnDoc() throws {
        let stream = records(1000)
        try withProcessor(resolver: { request in
            request.absoluteURI == "urn:records" ? .stream(stream, chunkByteCount: 997) : nil
        }) { processor in
            let value = try processor.evaluate(
                "count(doc(\"urn:records\")//record), string(doc(\"urn:records\")//record[last()])")
            #expect(value.description == "1000\n\"é\"")
        }
        #expect(stream.streamStatus == .closed)
    }

    @Test("other kinds read the chunks whole")
    func otherKinds() throws {
        try withProcessor(resolver: { _ in .chunks([Array("a".utf8), Array("€".utf8), Array("b".utf8)]) }) {
            processor in
            let value = try processor.evaluate("unparsed-text(\"urn:text\")")
            #expect(value.description == "\"a€b\"")
        }
    }

    @Test("a streamed principal source is read as it is parsed")
    func streamedSource() throws {
        let stream = records(3000)
        try withProcessor(resolver: { request in
            request.absoluteURI == "urn:records" ? .stream(stream, chunkByteCount: 4096) : nil
        }) { processor in
            let compiled = try processor.compileStylesheet("""
                <xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
                  <xsl:mode streamable="yes"/>
                  <xsl:output method="text"/>
                  <xsl:template match="/"><xsl:value-of select="count(records/record)"/></xsl:template>
                </xsl:stylesheet>
                """)
            #expect(try compiled.transform(streamedSource: "urn:records").output == "3000")
        }
        #expect(stream.streamStatus == .closed)
    }
}
