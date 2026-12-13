package dev.tinyactors.sxml

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Native memory for calls into core (D342): the frame of each function and
 * the structs it points to, each a direct buffer in the platform's byte
 * order, laid out as the accessors of [Core] say (generated from clang's
 * layouts). The arena keeps every buffer it made reachable until it is
 * closed, so core never sees freed memory while it may read it.
 */
internal class CoreArena : AutoCloseable {
    private val buffers = ArrayList<ByteBuffer>()

    /** A zeroed block of [size] bytes. */
    fun allocate(size: Long): CoreBlock = CoreBlock.allocate(size).also { buffers.add(it.buffer) }

    /** A zeroed struct of [type]. */
    fun <T : CoreStruct> allocate(type: CoreType<T>): T = type.at(allocate(type.sizeOf), 0)

    /** A zeroed array of [count] structs of [type]: its address (that of
     *  a one-byte block for none) and its elements. */
    fun <T : CoreStruct> array(type: CoreType<T>, count: Int): Pair<Long, List<T>> {
        val block = allocate(type.sizeOf * count)
        return block.address to List(count) { index -> type.at(block, index * type.sizeOf) }
    }

    /** [bytes] copied into native memory and viewed by [view]. */
    fun put(view: Core.ByteView, bytes: ByteArray) {
        val block = allocate(bytes.size.toLong())
        block.buffer.duplicate().put(bytes)
        view.bytes = block.address
        view.byteCount = bytes.size.toLong()
    }

    /** [text]'s UTF-8 bytes copied into native memory and viewed by [view]. */
    fun put(view: Core.ByteView, text: String) = put(view, text.toByteArray(Charsets.UTF_8))

    /**
     * Runs the core function of a frame of [type], which [fill] fills, and
     * returns the frame with what the function wrote into it. The frame is
     * a block of its own, since core keeps no pointer to it: what fill
     * allocates from the arena stays as long as the arena.
     */
    fun <T : CoreStruct> call(type: CoreType<T>, fill: T.() -> Unit = {}): T {
        val frame = type.owned()
        frame.fill()
        val status = Native.coreCall(frame.coreFunction, frame.coreAddress)
        check(status == 0) { "sxml_call refused function ${frame.coreFunction} with status $status" }
        return frame
    }

    override fun close() {
        buffers.clear()
    }
}

/** A block of native memory, read and written at byte offsets. */
internal class CoreBlock(val buffer: ByteBuffer, val address: Long) {
    companion object {
        /** A zeroed block of [size] bytes that lives as long as it is
         *  reachable: for a struct core takes by value, never by pointer
         *  past the call, such as a sequence a value owns. */
        fun allocate(size: Long): CoreBlock {
            val buffer = ByteBuffer.allocateDirect(maxOf(size, 1L).toInt()).order(ByteOrder.nativeOrder())
            return CoreBlock(buffer, Native.coreAddress(buffer))
        }

        /** The [size] bytes at [address], memory core owns and keeps valid. */
        fun at(address: Long, size: Long): CoreBlock =
            CoreBlock(Native.coreView(address, size).order(ByteOrder.nativeOrder()), address)
    }
}

/**
 * A struct at [coreOffset] of [coreBlock], [coreSize] bytes. A frame also
 * knows the number of its function, [coreFunction]. Generated subclasses
 * read and write its fields by name.
 */
internal abstract class CoreStruct(
    val coreBlock: CoreBlock,
    val coreOffset: Long,
    val coreSize: Long,
    val coreFunction: Int = -1,
) {
    val coreAddress: Long get() = coreBlock.address + coreOffset

    protected fun getLong(at: Long): Long = coreBlock.buffer.getLong(index(at))
    protected fun putLong(at: Long, value: Long) { coreBlock.buffer.putLong(index(at), value) }
    protected fun getInt(at: Long): Int = coreBlock.buffer.getInt(index(at))
    protected fun putInt(at: Long, value: Int) { coreBlock.buffer.putInt(index(at), value) }
    protected fun getShort(at: Long): Short = coreBlock.buffer.getShort(index(at))
    protected fun putShort(at: Long, value: Short) { coreBlock.buffer.putShort(index(at), value) }
    protected fun getFloat(at: Long): Float = coreBlock.buffer.getFloat(index(at))
    protected fun putFloat(at: Long, value: Float) { coreBlock.buffer.putFloat(index(at), value) }
    protected fun getDouble(at: Long): Double = coreBlock.buffer.getDouble(index(at))
    protected fun putDouble(at: Long, value: Double) { coreBlock.buffer.putDouble(index(at), value) }
    protected fun getByte(at: Long): Byte = coreBlock.buffer.get(index(at))
    protected fun putByte(at: Long, value: Byte) { coreBlock.buffer.put(index(at), value) }

    /** Copies every byte of [source], a struct of the same type, into this one. */
    fun copyFrom(source: CoreStruct) {
        require(source.javaClass == javaClass) { "cannot copy ${source.javaClass} into $javaClass" }
        val from = source.coreBlock.buffer.duplicate()
        from.limit(source.coreOffset.toInt() + coreSize.toInt())
        from.position(source.coreOffset.toInt())
        val to = coreBlock.buffer.duplicate()
        to.position(index(0))
        to.put(from)
    }

    private fun index(at: Long): Int = (coreOffset + at).toInt()
}

/** A struct type: its size, alignment and how to view one. */
internal open class CoreType<T : CoreStruct>(
    val sizeOf: Long,
    val alignOf: Long,
    val at: (CoreBlock, Long) -> T,
) {
    /** The struct at [address], memory core owns and keeps valid. */
    fun of(address: Long): T = at(CoreBlock.at(address, sizeOf), 0)

    /** A zeroed struct in a block of its own, as [CoreBlock.allocate]. */
    fun owned(): T = at(CoreBlock.allocate(sizeOf), 0)

    /** The [index]th struct of an array at [address] that core owns. */
    fun of(address: Long, index: Long): T = of(address + index * sizeOf)

    /**
     * Runs callback number [callback] (CoreCallback) of the operations
     * table at [table], an interface core made, on a frame of this type,
     * which [fill] fills, as sxml_call_through does; returns the frame
     * with what the callback wrote into it.
     */
    fun through(callback: Int, table: Long, fill: T.() -> Unit): T {
        val frame = owned()
        frame.fill()
        val status = Native.coreThrough(callback, table, frame.coreAddress)
        check(status == 0) { "sxml_call_through refused callback $callback with status $status" }
        return frame
    }
}

/** The bytes a view shows, copied; empty for no bytes. */
internal fun Core.ByteView.toByteArray(): ByteArray {
    if (byteCount == 0L) return ByteArray(0)
    val view = Native.coreView(bytes, byteCount)
    return ByteArray(view.remaining()).also { view.get(it) }
}

/** What core calls back: [answer] reads a frame of [callback] and writes its result. */
internal fun interface CoreCallbacks {
    fun answer(callback: Int, frame: Long)
}

/**
 * The state of an interface whose operations come from
 * [Native.coreOperations]: an sxml_call_target that sends each callback to
 * [callbacks]. It holds a global reference to them until closed. A callback
 * that throws is not answered, and core sees the callback fail.
 */
internal class CoreTarget(arena: CoreArena, callbacks: CoreCallbacks) : AutoCloseable {
    /** The first Throwable a callback threw, rethrown by the caller after the call. */
    var failure: Throwable? = null
        private set

    private val target = arena.allocate(Core.CallTarget)
    val address: Long get() = target.coreAddress
    private var open = true

    init {
        Native.coreTarget(address, CoreCallbacks { callback, frame ->
            try {
                callbacks.answer(callback, frame)
            } catch (thrown: Throwable) {
                if (failure == null) failure = thrown
            }
        })
    }

    override fun close() {
        if (open) {
            open = false
            Native.coreTargetRelease(address)
        }
    }
}
