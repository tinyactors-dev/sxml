// Streamed output and input (D294, D341): sinks that receive serialized
// output a chunk at a time, chunk sources a resolver answers with, and the
// package's chunking of core's output streams under them. Golden:
// bindings/javascript/src/stream.ts.
//
// A call runs synchronously, so a sink is called during the call that
// serializes, once per chunk (`Processor(outputChunkByteCount:)`, 65,536
// bytes by default), with a copy of the bytes, and a chunk source is read
// during the call that parses its document. Neither may use the processor.
import Foundation

/// Receives serialized output a chunk at a time: each chunk, then
/// `close()` when the output is complete, or `abort(_:)` when the call
/// fails (with its error) or the result document was abandoned. An error
/// it throws stops the call, which rethrows it. It must not use the
/// processor (`SxmlUsageError.resolverUsesProcessor`).
public protocol OutputSink {
    func write(_ chunk: [UInt8]) throws
    func close() throws
    func abort(_ error: any Error)
}

extension OutputSink {
    public func close() throws {}
    public func abort(_ error: any Error) {}
}

/// A sink that hands each chunk to a closure: `.chunks { chunk in ... }`.
public struct ChunkSink: OutputSink {
    private let body: ([UInt8]) throws -> Void

    public init(_ body: @escaping ([UInt8]) throws -> Void) {
        self.body = body
    }

    public func write(_ chunk: [UInt8]) throws {
        try body(chunk)
    }
}

/// A sink that writes to an open Foundation `OutputStream` (a file, a
/// socket): `.stream(stream)`. It closes the stream when the output ends.
public struct StreamSink: OutputSink {
    private let stream: OutputStream

    public init(_ stream: OutputStream) {
        self.stream = stream
    }

    public func write(_ chunk: [UInt8]) throws {
        var written = 0
        while written < chunk.count {
            let count = chunk[written...].withUnsafeBufferPointer { buffer in
                stream.write(buffer.baseAddress!, maxLength: buffer.count)
            }
            if count <= 0 {
                throw stream.streamError ?? CocoaError(.fileWriteUnknown)
            }
            written += count
        }
    }

    public func close() throws {
        stream.close()
    }

    public func abort(_ error: any Error) {
        stream.close()
    }
}

extension OutputSink where Self == ChunkSink {
    /// A sink that hands each chunk to body.
    public static func chunks(_ body: @escaping ([UInt8]) throws -> Void) -> ChunkSink {
        ChunkSink(body)
    }
}

extension OutputSink where Self == StreamSink {
    /// A sink that writes to an open stream and closes it at the end.
    public static func stream(_ stream: OutputStream) -> StreamSink {
        StreamSink(stream)
    }
}

/// A resolver's answer for an XML document, its bytes a part at a time
/// (`Resource.chunks`): read as the document is parsed, so a document XSLT
/// streams (`transform(streamedSource:)`, xsl:source-document
/// streamable="yes") is never whole in memory; fn:doc reads it whole first.
/// For the other resource kinds it is read whole.
public typealias ChunkSource = any Sequence<[UInt8]>

extension Resource {
    /// The bytes of an `InputStream`, read a chunk at a time and closed
    /// when sxml no longer reads them. A read error stops the call, which
    /// throws it.
    public static func stream(_ stream: InputStream, chunkByteCount: Int = 65536) -> Resource {
        .chunks(InputStreamChunks(stream: stream, chunkByteCount: chunkByteCount))
    }
}

/// An `InputStream` as a sequence of chunks; it keeps its read error.
final class InputStreamChunks: Sequence, IteratorProtocol {
    private let stream: InputStream
    private let chunkByteCount: Int
    private(set) var error: (any Error)?

    init(stream: InputStream, chunkByteCount: Int) {
        self.stream = stream
        self.chunkByteCount = Swift.max(chunkByteCount, 1)
    }

    func next() -> [UInt8]? {
        if stream.streamStatus == .notOpen {
            stream.open()
        }
        var chunk = [UInt8](repeating: 0, count: chunkByteCount)
        let count = chunk.withUnsafeMutableBufferPointer { buffer in
            stream.read(buffer.baseAddress!, maxLength: buffer.count)
        }
        if count < 0 {
            error = stream.streamError ?? CocoaError(.fileReadUnknown)
            return nil
        }
        if count == 0 {
            return nil
        }
        return Array(chunk[..<count])
    }

    func close() {
        stream.close()
    }
}

/// Reads one chunk source into the buffers core lends.
final class ChunkReader {
    private let source: ChunkSource
    private var iterator: any IteratorProtocol<[UInt8]>
    private var pending: ArraySlice<UInt8> = []
    private var isDone = false

    init(_ source: ChunkSource) {
        self.source = source
        iterator = source.makeIterator()
    }

    /// Fills the front of buffer; returns the byte count and whether the
    /// source ended.
    func read(into buffer: UnsafeMutableRawBufferPointer) throws -> (Int, Bool) {
        var filled = 0
        while filled < buffer.count {
            if pending.isEmpty {
                if isDone {
                    break
                }
                guard let chunk = iterator.next() else {
                    isDone = true
                    if let error = (source as? InputStreamChunks)?.error {
                        throw error
                    }
                    break
                }
                pending = chunk[...]
                continue
            }
            let count = min(pending.count, buffer.count - filled)
            pending.prefix(count).withUnsafeBytes { bytes in
                UnsafeMutableRawBufferPointer(rebasing: buffer[filled..<(filled + count)])
                    .copyMemory(from: bytes)
            }
            pending = pending.dropFirst(count)
            filled += count
        }
        return (filled, isDone && pending.isEmpty)
    }

    func close() {
        isDone = true
        (source as? InputStreamChunks)?.close()
    }

    /// The whole source, for the kinds a byte reader cannot deliver.
    static func readWhole(_ source: ChunkSource) throws -> [UInt8] {
        var whole: [UInt8] = []
        for chunk in source {
            whole.append(contentsOf: chunk)
        }
        if let error = (source as? InputStreamChunks)?.error {
            throw error
        }
        return whole
    }
}

/// Routes one call's output events to sinks: bytes go to the principal
/// sink, or to the sink of the result document open now, which
/// openDocument chooses; output without a sink is gathered as text.
final class OutputRouter {
    private let principal: (any OutputSink)?
    private let openDocument: ((String) throws -> (any OutputSink)?)?
    private var documentURI: String?
    private var documentSink: (any OutputSink)?
    private var documentBytes: [UInt8] = []
    private var principalBytes: [UInt8] = []
    private(set) var gathered: [ResultDocument] = []

    init(_ principal: (any OutputSink)?,
         openDocument: ((String) throws -> (any OutputSink)?)? = nil)
    {
        self.principal = principal
        self.openDocument = openDocument
    }

    enum Event {
        case bytes
        case resultDocumentOpened
        case resultDocumentClosed
    }

    func event(_ kind: Event, bytes: [UInt8], isAbandoned: Bool) throws {
        switch kind {
        case .bytes:
            if documentURI == nil {
                if let principal {
                    try principal.write(bytes)
                } else {
                    principalBytes.append(contentsOf: bytes)
                }
            } else if let documentSink {
                try documentSink.write(bytes)
            } else {
                documentBytes.append(contentsOf: bytes)
            }
        case .resultDocumentOpened:
            let uri = String(decoding: bytes, as: UTF8.self)
            documentURI = uri
            documentBytes = []
            documentSink = try openDocument?(uri)
        case .resultDocumentClosed:
            let uri = documentURI ?? ""
            if let documentSink {
                self.documentSink = nil
                if isAbandoned {
                    documentSink.abort(SxmlError.abandoned(uri))
                } else {
                    try documentSink.close()
                }
            } else if !isAbandoned {
                gathered.append(ResultDocument(
                    uri: uri, output: String(decoding: documentBytes, as: UTF8.self), value: nil))
            }
            documentURI = nil
            documentBytes = []
        }
    }

    /// The principal output gathered without a principal sink.
    var principalOutput: String {
        String(decoding: principalBytes, as: UTF8.self)
    }

    /// Ends the principal sink and a result document left open.
    func finish(failure: (any Error)?) throws {
        if let documentSink {
            self.documentSink = nil
            documentSink.abort(failure ?? SxmlError.abandoned(documentURI ?? ""))
        }
        if let failure {
            principal?.abort(failure)
        } else {
            try principal?.close()
        }
    }
}

/// The output of a serializing call in chunks of the processor's
/// outputChunkByteCount, handed to a router: core writes bytes as it
/// makes them, and the package gathers them into chunks (D343).
final class ChunkedOutput {
    private let router: OutputRouter
    private let capacity: Int
    private var chunk: [UInt8] = []

    init(_ router: OutputRouter, capacity: Int) {
        self.router = router
        self.capacity = Swift.max(capacity, 1)
        chunk.reserveCapacity(self.capacity)
    }

    func write(_ bytes: UnsafeBufferPointer<UInt8>) throws {
        var offset = 0
        while offset < bytes.count {
            let copied = Swift.min(bytes.count - offset, capacity - chunk.count)
            chunk.append(contentsOf: UnsafeBufferPointer(rebasing: bytes[offset..<(offset + copied)]))
            offset += copied
            if chunk.count == capacity {
                try flush()
            }
        }
    }

    /// Hands on the bytes gathered, if any.
    func flush() throws {
        if chunk.isEmpty {
            return
        }
        let bytes = chunk
        chunk.removeAll(keepingCapacity: true)
        try router.event(.bytes, bytes: bytes, isAbandoned: false)
    }

    /// A result document opened or closed: the bytes before it go first,
    /// or are dropped when it was abandoned.
    func mark(_ kind: OutputRouter.Event, uri: [UInt8], isAbandoned: Bool) throws {
        if isAbandoned {
            chunk.removeAll(keepingCapacity: true)
        } else {
            try flush()
        }
        try router.event(kind, bytes: uri, isAbandoned: isAbandoned)
    }
}

extension Optional where Wrapped == OutputRouter {
    /// Runs call, then closes the router's sinks, or aborts them with the
    /// call's failure.
    func finishing<Result>(_ call: () throws -> Result) throws -> Result {
        guard let router = self else {
            return try call()
        }
        let result: Result
        do {
            result = try call()
        } catch {
            try? router.finish(failure: error)
            throw error
        }
        try router.finish(failure: nil)
        return result
    }
}
