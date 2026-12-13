package dev.tinyactors.sxml

/**
 * A processor's native side and the handles made with it, kept apart from
 * the [Processor] the caller holds, so that the cleaner actions can refer
 * to it without keeping the caller's objects reachable.
 *
 * Every use holds its monitor (`synchronized(state)`, D35: one thread at a
 * time per processor), cleaner actions included. The monitor is
 * reentrant, so the resolver, which runs inside a call on the calling
 * thread, reaches [enter] and is refused there.
 */
internal class ProcessorState(
    private val resolver: Resolver?,
    private val collationData: () -> ByteArray?,
    /** The size of the chunks an [OutputSink] receives. */
    val outputChunkByteCount: Int,
) {
    /** The glue's processor (sxml_kotlin_processor); 0 once destroyed. */
    var processor: Long = 0

    /** Handles not yet released: handle to HandleKind. */
    private val live = LinkedHashMap<Long, Int>()

    /** What the resolver, a sink or a chunk source threw during the
     *  current call. */
    private var pendingException: Throwable? = null

    /** True while a callback of a call runs: the resolver, a sink, a
     *  chunk source. */
    private var isInResolver = false

    /** The answer of the last resolve, read and cleared by the glue. */
    @JvmField var resolverAnswer: ByteArray? = null

    /** The last resolve's chunk source, as its reader identifier; 0 for
     *  none. Read by the glue. */
    @JvmField var resolverReader: Int = 0

    /** The answer of the last readChunks: its bytes and whether the source
     *  ended. Read by the glue. */
    @JvmField var readAnswer: ByteArray? = null
    @JvmField var readIsEnd: Boolean = true

    /** The chunk sources the resolver delivered, by reader identifier. */
    private val readers = HashMap<Int, ChunkReader>()
    private var nextReaderIdentifier = 1

    /** The sinks of the call that serializes now. */
    var router: OutputRouter? = null

    /** parse-json(${'$'}json), compiled when first needed. */
    var jsonExpression: Long = 0

    /** What processorDestroy found still allocated. */
    var leakedAllocationCount = 0

    val isClosed: Boolean get() = processor == 0L

    /** Checks the processor usable at the start of a call. */
    fun enter() {
        check(processor != 0L) { "sxml: this processor has been closed" }
        check(!isInResolver) { "sxml: a resolver must not use its processor" }
        pendingException = null
    }

    fun track(kind: Int, handle: Long) {
        live[handle] = kind
    }

    /** Releases a handle unless the processor released it already. */
    fun releaseHandle(kind: Int, handle: Long) {
        if (processor == 0L || live.remove(handle) == null) {
            return
        }
        Native.release(ReleaseRequest(processor, kind, handle))
    }

    /** Releases every handle, then the processor. */
    fun destroy() {
        if (processor == 0L) {
            return
        }
        for ((handle, kind) in live) {
            Native.release(ReleaseRequest(processor, kind, handle))
        }
        live.clear()
        if (jsonExpression != 0L) {
            Native.release(ReleaseRequest(processor, HandleKind.EXPRESSION, jsonExpression))
            jsonExpression = 0
        }
        val request = ProcessorRequest(processor)
        Native.processorDestroy(request)
        leakedAllocationCount = request.allocationCount
        processor = 0
    }

    /** Whether a call failed: the resolver threw, or the call wrote an
     *  error (a validation that finds a node invalid writes none). */
    fun hasFailed(request: NativeRequest): Boolean = pendingException != null || request.error.status != 0

    /** The failure of a call: what the resolver threw, else the error the
     *  call wrote. */
    fun failure(request: NativeRequest): Throwable {
        val exception = pendingException
        if (exception != null) {
            pendingException = null
            return exception
        }
        return request.error.toException()
    }

    /** The failure of a call as [failure] gives it, kept for the caller. */
    fun peekFailure(request: NativeRequest): Throwable = pendingException ?: request.error.toException()

    /** Runs body as a callback of a call: the processor refuses to be
     *  used, and what body throws is kept for the call to rethrow. */
    private inline fun callback(body: () -> Unit): Int {
        isInResolver = true
        try {
            body()
            return STATUS_OK
        } catch (exception: Throwable) {
            pendingException = pendingException ?: exception
            return STATUS_INPUT_OUTPUT_FAILED
        } finally {
            isInResolver = false
        }
    }

    /** The output writer bridge, called by the glue for each output event
     *  of a call that writes to sinks. */
    @Suppress("unused") // Called from sxml_kotlin_jni.c.
    fun routeOutput(kind: Int, bytes: ByteArray, isAbandoned: Boolean): Int = callback {
        router?.event(kind, bytes, isAbandoned)
    }

    /** The byte reader bridge: at most capacity bytes of a chunk source in
     *  [readAnswer], and in [readIsEnd] whether it ended. */
    @Suppress("unused") // Called from sxml_kotlin_jni.c.
    fun readChunks(identifier: Int, capacity: Int): Int {
        readAnswer = null
        readIsEnd = true
        return callback {
            val reader = readers[identifier] ?: return@callback
            val (bytes, isEnd) = reader.read(capacity)
            readAnswer = bytes
            readIsEnd = isEnd
        }
    }

    /** The byte reader's release: closes the chunk source. */
    @Suppress("unused") // Called from sxml_kotlin_jni.c.
    fun releaseChunks(identifier: Int) {
        try {
            readers.remove(identifier)?.close()
        } catch (_: Throwable) {
            // sxml no longer reads it; a failure to close changes nothing.
        }
    }

    /**
     * The resolver bridge (D238), called by the glue during a call. Asks
     * the resolver, keeps its answer in [resolverAnswer] and returns
     * SXML_STATUS_OK; keeps what it throws and returns
     * SXML_STATUS_INPUT_OUTPUT_FAILED, so that the call rethrows it and the
     * glue never sees a pending exception.
     */
    @Suppress("unused") // Called from sxml_kotlin_jni.c.
    fun resolve(kind: Int, uriReference: ByteArray, absoluteUri: ByteArray): Int {
        resolverAnswer = null
        resolverReader = 0
        val request = ResourceRequest(ResourceKind.of(kind), uriReference.decodeToString(), absoluteUri.decodeToString())
        var answer: ByteArray? = null
        if (resolver != null) {
            isInResolver = true
            try {
                answer = when (val resource = resolver.resolve(request)) {
                    null -> null
                    is Resource.Text -> resource.text.encodeToByteArray()
                    is Resource.Bytes -> resource.bytes
                    // An XML document is read as it is parsed; the other kinds whole.
                    is Resource.Chunks -> if (request.kind == ResourceKind.XML_DOCUMENT) {
                        val identifier = nextReaderIdentifier
                        nextReaderIdentifier = if (identifier == Int.MAX_VALUE) 1 else identifier + 1
                        readers[identifier] = ChunkReader(resource)
                        resolverReader = identifier
                        return STATUS_OK
                    } else {
                        ChunkReader.readWhole(resource)
                    }
                }
            } catch (exception: Throwable) {
                pendingException = exception
                return STATUS_INPUT_OUTPUT_FAILED
            } finally {
                isInResolver = false
            }
        }
        if (answer == null && request.kind == ResourceKind.COLLATION_DATA && request.absoluteUri == DUCET_URI) {
            answer = collationData()
        }
        resolverAnswer = answer
        return STATUS_OK
    }

    companion object {
        private const val STATUS_OK = 0
        private const val STATUS_INPUT_OUTPUT_FAILED = 13

        /** The URI the uca-collation feature asks for its DUCET by. */
        private const val DUCET_URI = "http://www.unicode.org/Public/UCA/16.0.0/allkeys.txt"
    }
}
