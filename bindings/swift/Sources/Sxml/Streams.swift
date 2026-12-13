// Streamed output and input (D294, D341): sinks that receive serialized
// output a chunk at a time, chunk sources a resolver answers with, and the
// shim's output writer and byte reader (bindings/host/sxml_host.h,
// "Streams") under them. Golden: bindings/javascript/src/stream.ts.
//
// A call runs synchronously, so a sink is called during the call that
// serializes, once per chunk (`Processor(outputChunkByteCount:)`, 65,536
// bytes by default), with a copy of the bytes, and a chunk source is read
// during the call that parses its document. Neither may use the processor.
import Foundation
internal import CSxmlHost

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

/// Reads one chunk source into the buffers the shim lends.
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

    func event(_ kind: UInt32, bytes: [UInt8], isAbandoned: Bool) throws {
        switch kind {
        case SXML_HOST_OUTPUT_EVENT_KIND_BYTES.rawValue:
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
        case SXML_HOST_OUTPUT_EVENT_KIND_RESULT_DOCUMENT_OPENED.rawValue:
            let uri = String(decoding: bytes, as: UTF8.self)
            documentURI = uri
            documentBytes = []
            documentSink = try openDocument?(uri)
        default:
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

extension Processor {
    /// Runs call, a call of the shim that serializes, with its output
    /// written to router's sinks (or as before without a router), and
    /// ends them as the call ends: aborted when failed says it failed.
    /// Returns what a sink's close threw beside the result, which the
    /// caller then releases.
    func streaming<Result>(_ router: OutputRouter?, failed: (Result) -> Bool,
                           _ call: () -> Result) -> (Result, (any Error)?)
    {
        guard let router else {
            return (call(), nil)
        }
        var configuration = sxml_host_output_configuration(
            writer: sxml_host_output_writer(
                state: Unmanaged.passUnretained(state).toOpaque(), write: routeOutput),
            chunk_byte_count: UInt32(clamping: state.outputChunkByteCount))
        _ = sxml_host_set_output(handle, &configuration)
        state.router = router
        let result = call()
        state.router = nil
        var reset = sxml_host_output_configuration(
            writer: sxml_host_output_writer(state: nil, write: nil), chunk_byte_count: 0)
        _ = sxml_host_set_output(handle, &reset)
        // The failure stays readable for the caller: only peeked here.
        do {
            try router.finish(failure: failed(result) ? (state.pendingError ?? failure()) : nil)
            return (result, nil)
        } catch {
            return (result, error)
        }
    }

    /// streaming for a call that returns a status: throws what a sink's
    /// close threw.
    func streamingStatus(_ router: OutputRouter?, _ call: () -> UInt32) throws -> UInt32 {
        let (status, sinkError) = streaming(router, failed: { $0 != SXML_STATUS_OK.rawValue }, call)
        if let sinkError {
            throw sinkError
        }
        return status
    }

    /// Makes the processor's chunk sources readable (at creation).
    func installByteReader() {
        var reader = sxml_host_byte_reader(
            state: Unmanaged.passUnretained(state).toOpaque(),
            read: readChunks, release: releaseChunks)
        _ = sxml_host_set_byte_reader(handle, &reader)
    }
}

/// Runs body as a callback of a call: the processor refuses to be used,
/// and an error body throws is kept for the call to rethrow.
private func callback(_ rawState: UnsafeMutableRawPointer?,
                      _ body: (ProcessorState) throws -> Void) -> UInt32
{
    guard let rawState else {
        return SXML_STATUS_OK.rawValue
    }
    let state = Unmanaged<ProcessorState>.fromOpaque(rawState).takeUnretainedValue()
    state.isInResolver = true
    defer { state.isInResolver = false }
    do {
        try body(state)
        return SXML_STATUS_OK.rawValue
    } catch {
        state.pendingError = state.pendingError ?? error
        return SXML_STATUS_INPUT_OUTPUT_FAILED.rawValue
    }
}

/// The shim's output writer (sxml_host_output_writer).
private func routeOutput(_ rawState: UnsafeMutableRawPointer?,
                         _ event: UnsafePointer<sxml_host_output_event>?) -> UInt32
{
    guard let event = event?.pointee else {
        return SXML_STATUS_INVALID_ARGUMENT.rawValue
    }
    let bytes: [UInt8] =
        if let pointer = event.bytes.bytes, event.bytes.byte_count > 0 {
            Array(UnsafeBufferPointer(start: pointer, count: event.bytes.byte_count))
        } else {
            []
        }
    return callback(rawState) { state in
        try state.router?.event(event.output_event_kind, bytes: bytes, isAbandoned: event.is_abandoned != 0)
    }
}

/// The shim's byte reader: fills the lent buffer from a chunk source.
private func readChunks(_ rawState: UnsafeMutableRawPointer?,
                        _ request: UnsafeMutablePointer<sxml_host_read_request>?) -> UInt32
{
    guard let request else {
        return SXML_STATUS_INVALID_ARGUMENT.rawValue
    }
    request.pointee.byte_count = 0
    request.pointee.is_end = 1
    return callback(rawState) { state in
        guard let reader = state.readers[request.pointee.reader_identifier] else {
            return
        }
        let buffer = UnsafeMutableRawBufferPointer(
            start: request.pointee.buffer.bytes, count: request.pointee.buffer.byte_count)
        let (count, isEnd) = try reader.read(into: buffer)
        request.pointee.byte_count = UInt32(count)
        request.pointee.is_end = isEnd ? 1 : 0
    }
}

/// The shim's release of a byte reader: closes its chunk source.
private func releaseChunks(_ rawState: UnsafeMutableRawPointer?, _ identifier: UInt32) {
    guard let rawState else {
        return
    }
    let state = Unmanaged<ProcessorState>.fromOpaque(rawState).takeUnretainedValue()
    state.readers.removeValue(forKey: identifier)?.close()
}
