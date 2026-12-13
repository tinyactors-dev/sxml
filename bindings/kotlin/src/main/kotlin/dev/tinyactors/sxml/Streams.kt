package dev.tinyactors.sxml

import java.io.InputStream
import java.io.OutputStream

/*
 * Streamed output and input (D294, D341): sinks that receive serialized
 * output a chunk at a time, chunk sources a resolver answers with
 * ([Resource.Chunks]), and the routing of a call's output events to
 * them. Golden:
 * bindings/javascript/src/stream.ts.
 *
 * A call runs synchronously, so a sink is called during the call that
 * serializes, once per chunk (`Processor(outputChunkByteCount =)`, 65,536
 * bytes by default), with a copy of the bytes, and a chunk source is read
 * during the call that parses its document. Neither may use the processor.
 */

/**
 * Receives serialized output a chunk at a time: each chunk, then [close]
 * when the output is complete, or [abort] when the call fails (with its
 * failure) or the result document was abandoned. What it throws stops the
 * call, which rethrows it. It must not use the processor
 * ([IllegalStateException]). A lambda is a sink: `serializeTo(value) { chunk -> }`.
 */
fun interface OutputSink {
    fun write(chunk: ByteArray)

    fun close() {}

    fun abort(cause: Throwable) {}
}

/** A sink that writes to this stream (a file, a socket) and closes it when
 *  the output ends. */
fun OutputStream.asOutputSink(): OutputSink {
    val stream = this
    return object : OutputSink {
        override fun write(chunk: ByteArray) = stream.write(chunk)

        override fun close() = stream.close()

        override fun abort(cause: Throwable) = stream.close()
    }
}

/** The chunks of an input stream, read as they are asked for. */
internal fun InputStream.chunks(chunkByteCount: Int): Sequence<ByteArray> {
    require(chunkByteCount >= 1) { "sxml: a chunkByteCount of $chunkByteCount" }
    val stream = this
    return generateSequence {
        val chunk = ByteArray(chunkByteCount)
        val count = stream.read(chunk)
        if (count < 0) null else chunk.copyOf(count)
    }
}

/** Reads one chunk source into the buffers core lends. */
internal class ChunkReader(private val source: Resource.Chunks) {
    private val iterator = source.chunks.iterator()
    private var pending = EMPTY
    private var offset = 0
    private var isDone = false

    /** At most capacity bytes, and whether the source ended. */
    fun read(capacity: Int): Pair<ByteArray, Boolean> {
        val buffer = ByteArray(capacity)
        var filled = 0
        while (filled < capacity) {
            if (offset == pending.size) {
                if (isDone || !iterator.hasNext()) {
                    isDone = true
                    break
                }
                pending = iterator.next()
                offset = 0
                continue
            }
            val count = minOf(pending.size - offset, capacity - filled)
            pending.copyInto(buffer, filled, offset, offset + count)
            offset += count
            filled += count
        }
        return buffer.copyOf(filled) to (isDone && offset == pending.size)
    }

    fun close() {
        isDone = true
        source.close()
    }

    companion object {
        private val EMPTY = ByteArray(0)

        /** The whole source, for the kinds a byte reader cannot deliver. */
        fun readWhole(source: Resource.Chunks): ByteArray {
            val whole = java.io.ByteArrayOutputStream()
            try {
                for (chunk in source.chunks) {
                    whole.write(chunk)
                }
            } finally {
                source.close()
            }
            return whole.toByteArray()
        }
    }
}

/**
 * Routes one call's output events to sinks: bytes go to the principal
 * sink, or to the sink of the result document open now, which
 * openDocument chooses; output without a sink is gathered as text.
 */
internal class OutputRouter(
    private val principal: OutputSink?,
    private val openDocument: ((String) -> OutputSink?)? = null,
) {
    private var documentUri: String? = null
    private var documentSink: OutputSink? = null
    private val documentBytes = java.io.ByteArrayOutputStream()
    private val principalBytes = java.io.ByteArrayOutputStream()
    val gathered = ArrayList<ResultDocument>()

    fun event(kind: Int, bytes: ByteArray, isAbandoned: Boolean) {
        when (kind) {
            EVENT_BYTES -> {
                val sink = documentSink
                when {
                    documentUri == null -> principal?.write(bytes) ?: principalBytes.write(bytes)
                    sink != null -> sink.write(bytes)
                    else -> documentBytes.write(bytes)
                }
            }
            EVENT_RESULT_DOCUMENT_OPENED -> {
                val uri = bytes.decodeToString()
                documentUri = uri
                documentBytes.reset()
                documentSink = openDocument?.invoke(uri)
            }
            else -> {
                val uri = documentUri ?: ""
                val sink = documentSink
                documentSink = null
                documentUri = null
                if (sink != null) {
                    if (isAbandoned) sink.abort(abandoned(uri)) else sink.close()
                } else if (!isAbandoned) {
                    gathered.add(ResultDocument(uri, documentBytes.toByteArray().decodeToString(), null))
                }
                documentBytes.reset()
            }
        }
    }

    /** The principal output gathered without a principal sink. */
    val principalOutput: String get() = principalBytes.toByteArray().decodeToString()

    /** Ends the principal sink and a result document left open. */
    fun finish(failure: Throwable?) {
        val sink = documentSink
        if (sink != null) {
            documentSink = null
            sink.abort(failure ?: abandoned(documentUri ?: ""))
        }
        if (failure != null) principal?.abort(failure) else principal?.close()
    }

    companion object {
        /** The output events of a call: bytes, and a result document
         *  opened or closed. */
        const val EVENT_BYTES = 0
        const val EVENT_RESULT_DOCUMENT_OPENED = 1
        const val EVENT_RESULT_DOCUMENT_CLOSED = 2

        /** What a result document's sink is aborted with when the
         *  transformation abandoned it (as the JavaScript package's). */
        private fun abandoned(uri: String) =
            SxmlException(Status.DYNAMIC_ERROR, "", "", "", "the result document $uri was abandoned", "", 0, 0)
    }
}

/**
 * Gathers the serializer's writes into chunks of [capacity] bytes for
 * [router] (D294, D343: chunking is each binding's): a chunk is handed on
 * when it is full, and what is left when the output ends or a result
 * document opens or closes.
 */
internal class ChunkedOutput(private val router: OutputRouter, capacity: Int) {
    private val chunk = ByteArray(capacity)
    private var count = 0

    fun write(bytes: ByteArray) {
        var offset = 0
        while (offset < bytes.size) {
            val copied = minOf(bytes.size - offset, chunk.size - count)
            bytes.copyInto(chunk, count, offset, offset + copied)
            count += copied
            offset += copied
            if (count == chunk.size) flush()
        }
    }

    /** Hands on the bytes gathered, if any. */
    fun flush() {
        if (count == 0) return
        val bytes = chunk.copyOf(count)
        count = 0
        router.event(OutputRouter.EVENT_BYTES, bytes, false)
    }

    /** A result document opened ([OutputRouter.EVENT_RESULT_DOCUMENT_OPENED],
     *  its URI) or closed: the bytes gathered go first, or are dropped when
     *  the document was abandoned. */
    fun mark(kind: Int, uri: ByteArray, isAbandoned: Boolean) {
        if (isAbandoned) count = 0 else flush()
        router.event(kind, uri, isAbandoned)
    }
}

/**
 * Runs [call], which serializes into this router's sinks, and ends them as
 * it ends: aborted with its failure, which is rethrown (what an abort
 * throws is dropped), or closed, when what a close throws is thrown.
 */
internal inline fun <R> OutputRouter?.finishing(call: () -> R): R {
    if (this == null) return call()
    val result = try {
        call()
    } catch (failure: Throwable) {
        runCatching { finish(failure) }
        throw failure
    }
    finish(null)
    return result
}
