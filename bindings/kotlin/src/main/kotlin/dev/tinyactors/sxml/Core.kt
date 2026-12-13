package dev.tinyactors.sxml

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Native memory for one call into core (D342): the frame of the function
 * and the structs it points to, each a direct buffer in the platform's byte
 * order, laid out as CoreLayout says. The arena keeps every buffer it made
 * reachable until it is closed, so core never sees freed memory during the
 * call.
 */
internal class CoreArena : AutoCloseable {
    private val buffers = ArrayList<ByteBuffer>()

    /** A zeroed block of [size] bytes and its address. */
    fun allocate(size: Long): CoreBlock {
        val buffer = ByteBuffer.allocateDirect(maxOf(size, 1L).toInt()).order(ByteOrder.nativeOrder())
        buffers.add(buffer)
        return CoreBlock(buffer, Native.coreAddress(buffer))
    }

    /** UTF-8 bytes copied into native memory, as an sxml_byte_view's two fields. */
    fun text(text: String): Pair<Long, Long> {
        val bytes = text.toByteArray(Charsets.UTF_8)
        val block = allocate(bytes.size.toLong())
        block.buffer.put(0, bytes)
        return block.address to bytes.size.toLong()
    }

    /** Runs core function [function] on [frame]; throws when sxml_call refuses it. */
    fun call(function: Int, frame: CoreBlock) {
        val status = Native.coreCall(function, frame.address)
        check(status == 0) { "sxml_call refused function $function with status $status" }
    }

    override fun close() {
        buffers.clear()
    }
}

/** A block of native memory: fields are read and written at byte offsets. */
internal class CoreBlock(val buffer: ByteBuffer, val address: Long) {
    fun putLong(offset: Long, value: Long) = apply { buffer.putLong(offset.toInt(), value) }
    fun putInt(offset: Long, value: Int) = apply { buffer.putInt(offset.toInt(), value) }
    fun putByte(offset: Long, value: Byte) = apply { buffer.put(offset.toInt(), value) }
    fun getLong(offset: Long): Long = buffer.getLong(offset.toInt())
    fun getInt(offset: Long): Int = buffer.getInt(offset.toInt())

    /** Copies [size] bytes at [sourceOffset] of [source] to [targetOffset] of this block. */
    fun copy(source: CoreBlock, sourceOffset: Long, targetOffset: Long, size: Long) = apply {
        for (index in 0 until size.toInt()) {
            buffer.put(targetOffset.toInt() + index, source.buffer.get(sourceOffset.toInt() + index))
        }
    }
}
