/** Receives serialized output a chunk at a time: a function given each
 *  chunk, or an object whose write is given each chunk, close is called
 *  when the output is complete, and abort when the call fails (with the
 *  error it throws) or the result document was abandoned. Each chunk is
 *  the sink's own copy. A sink must not use the processor; an exception
 *  it throws stops the call, which rethrows it. */
export type OutputSink = ((chunk: Uint8Array) => void) | OutputSinkObject;
export interface OutputSinkObject {
    write(chunk: Uint8Array): void;
    close?(): void;
    abort?(reason: unknown): void;
}
/** A sink that decodes UTF-8 across chunk borders (TextDecoder in stream
 *  mode: a character whose bytes two chunks share is decoded once both
 *  arrived) and hands each decoded piece, never empty, to onText. */
export declare function textSink(onText: (text: string) => void): OutputSinkObject;
/** A sink that writes to a WHATWG WritableStream: each chunk is queued with
 *  the stream's writer at once (the call cannot await the stream), and
 *  the stream is closed, or aborted, after the call. Await done for the
 *  stream to finish. */
export declare function writableStreamSink(stream: WritableStream<Uint8Array>): OutputSinkObject & {
    readonly done: Promise<void>;
};
/** A ReadableStream of the output that produce writes to the sink it is
 *  given: produce runs when the stream is first read, and the stream
 *  errors with what it throws. */
export declare function outputReadableStream(produce: (sink: OutputSink) => void): ReadableStream<Uint8Array>;
/** What nodeStreamSink needs of a Node.js Writable. */
export interface NodeWritable {
    write(chunk: Uint8Array): boolean;
    end(): unknown;
    destroy(error?: Error): unknown;
}
/** A sink that writes to a Node.js Writable (a file, an HTTP response):
 *  write() is called for each chunk, whatever it returns (the stream
 *  buffers until the call returns), then end(), or destroy() on failure. */
export declare function nodeStreamSink(writable: NodeWritable): OutputSinkObject;
export declare const output_event_result_document_opened = 1;
export declare const output_event_result_document_closed = 2;
/** A synchronous source of a document's bytes, as a resolver may answer
 *  for kind 'xml-document' (D294): an iterable of chunks, such as a
 *  generator that reads a file with fs.readSync. Each chunk is
 *  Uint8Array or string (encoded as UTF-8). It is read as the document is
 *  parsed: a document XSLT streams (TransformOptions.streamedSource,
 *  xsl:source-document streamable="yes") is never whole in memory; fn:doc
 *  reads it whole first. It is closed (return()) when no longer read. */
export type ChunkSource = Iterable<Uint8Array | string>;
