package dev.tinyactors.sxml

/**
 * A processor's native side and what was made with it, kept apart from
 * the [Processor] the caller holds, so that the cleaner actions can refer
 * to it without keeping the caller's objects reachable.
 *
 * Every use holds its monitor (`synchronized(state)`, D35: one thread at a
 * time per processor), cleaner actions included. The monitor is
 * reentrant, so a callback, which runs inside a call on the calling
 * thread, reaches [enter] and is refused there.
 */
internal class ProcessorState(
    /** The size of the chunks an [OutputSink] receives. */
    val outputChunkByteCount: Int,
) {
    /** The processor over core; null once destroyed. */
    private var core: CoreProcessor? = null

    /** What was made and not yet released, in the order it was made. */
    private val live = LinkedHashSet<CoreOwned>()

    /** parse-json(${'$'}json), compiled when first needed. */
    var jsonExpression: CoreExpression? = null

    /** The bundle mounted now, kept reachable while it is. */
    var mountedBundle: Bundle? = null

    /** What destroy found still allocated. */
    var leakedAllocationCount = 0

    val isClosed: Boolean get() = core == null

    /** The processor over core, checked open. */
    val processor: CoreProcessor get() = core ?: throw IllegalStateException("sxml: this processor has been closed")

    fun open(processor: CoreProcessor) {
        core = processor
    }

    /** Checks the processor usable at the start of a call. */
    fun enter() {
        val processor = processor
        check(!processor.isInCallback) { "sxml: a resolver must not use its processor" }
        processor.callbackFailure = null
    }

    fun track(owned: CoreOwned) {
        live.add(owned)
    }

    /** Releases what was made unless the processor released it already. */
    fun release(owned: CoreOwned) {
        if (core == null || !live.remove(owned)) {
            return
        }
        owned.release()
    }

    /** Releases everything made, then the processor. */
    fun destroy() {
        val processor = core ?: return
        for (owned in live) {
            owned.release()
        }
        live.clear()
        jsonExpression?.release()
        jsonExpression = null
        leakedAllocationCount = processor.destroy().toInt()
        core = null
    }
}
