package dev.tinyactors.sxml

/**
 * What a processor made, held by the object the caller has (a value, an
 * expression, a query, a stylesheet or a schema). It is released once: by
 * close(), by closing its processor, or by the cleaner after the owner is
 * unreachable (D238). Every use holds the processor's lock (D35).
 */
internal class NativeHandle<T : CoreOwned>(owner: Any, val processor: Processor, owned: T, private val what: String) {
    private var owned: T? = owned
    private val registration: NativeCleaner.Registration

    init {
        // The action refers to the state and what was made, not to the
        // owner, which it must not keep reachable.
        val state = processor.state
        val released: CoreOwned = owned
        state.track(released)
        registration = NativeCleaner.register(owner) { synchronized(state) { state.release(released) } }
    }

    /** What was made, checked usable; the caller holds the processor's lock. */
    fun get(): T {
        val made = owned
        check(made != null && !processor.state.isClosed) { "sxml: this $what has been closed" }
        return made
    }

    /** Releases it. Idempotent. */
    fun close() {
        synchronized(processor.state) { owned = null }
        registration.clean()
    }
}
