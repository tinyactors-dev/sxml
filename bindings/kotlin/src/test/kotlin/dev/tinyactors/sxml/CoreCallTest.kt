package dev.tinyactors.sxml

import java.io.ByteArrayOutputStream
import kotlin.test.assertEquals
import kotlin.test.assertFailsWith
import kotlin.test.assertNotEquals
import kotlin.test.assertTrue

/*
 * The spike path (D342) through Native.coreCall alone: create a processor,
 * parse, compile and evaluate XPath, serialize, and release everything,
 * every frame and struct filled through the generated accessors of Core.
 * Serializing goes once into a core output buffer and once into a Kotlin
 * output stream, through the generated callbacks.
 */

private const val OK = CoreEnum.Status.OK

/** The spike's value, "35", and what releases it. */
private class SpikeValue(val arena: CoreArena) {
    val allocator = arena.call(Core.DefaultAllocatorFrame).returned
    val processor: Long
    val expression: Long
    val context: Core.Sequence
    val value: Core.Sequence = arena.allocate(Core.Sequence)
    val itemHeap: Long

    init {
        val processorSlot = arena.allocate(8)
        val create = arena.call(Core.ProcessorCreateFrame) {
            allocator.copyFrom(this@SpikeValue.allocator)
            configuration = arena.allocate(Core.ProcessorConfiguration)
                .apply { allocator.copyFrom(this@SpikeValue.allocator) }.coreAddress
            processor = processorSlot.address
        }
        assertEquals(OK, create.returned)
        processor = processorSlot.buffer.getLong(0)
        assertNotEquals(0L, processor)

        val document = arena.allocate(Core.Item)
        val parse = arena.call(Core.ProcessorParseDocumentFrame) {
            processor = this@SpikeValue.processor
            request = arena.allocate(Core.XmlParseRequest)
                .apply { arena.put(input, "<order><item qty=\"2\"/><item qty=\"3\"/></order>") }.coreAddress
            documentNode = document.coreAddress
        }
        assertEquals(OK, parse.returned)

        val expressionSlot = arena.allocate(8)
        val compile = arena.call(Core.XpathExpressionCreateFrame) {
            allocator.copyFrom(this@SpikeValue.allocator)
            configuration = arena.allocate(Core.XpathExpressionConfiguration).apply {
                processor = this@SpikeValue.processor
                arena.put(expressionText, "sum(/order/item/@qty) * 7")
            }.coreAddress
            expression = expressionSlot.address
        }
        assertEquals(OK, compile.returned)
        expression = expressionSlot.buffer.getLong(0)

        context = arena.call(Core.SequenceFromItemFrame) { item.copyFrom(document) }.returned
        val evaluate = arena.call(Core.XpathExpressionEvaluateFrame) {
            expression = this@SpikeValue.expression
            request = arena.allocate(Core.XpathEvaluationRequest).apply {
                dynamicContext.hasContextValue = true
                dynamicContext.contextValue.copyFrom(context)
            }.coreAddress
            result = value.coreAddress
        }
        assertEquals(OK, evaluate.returned)
        itemHeap = arena.call(Core.ProcessorGetItemHeapFrame) { processor = this@SpikeValue.processor }.returned
    }

    /** Serializes the value as text into [stream]; returns core's status. */
    fun serialize(stream: Core.OutputStream): Int = arena.call(Core.SerializeSequenceFrame) {
        itemHeap = this@SpikeValue.itemHeap
        request = arena.allocate(Core.SerializationRequest).apply {
            value.copyFrom(this@SpikeValue.value)
            serializationParameters.serializationMethod = CoreEnum.SerializationMethod.TEXT
        }.coreAddress
        outputStream.copyFrom(stream)
    }.returned

    fun release() {
        arena.call(Core.SequenceReleaseFrame) { sequence.copyFrom(value) }
        arena.call(Core.SequenceReleaseFrame) { sequence.copyFrom(context) }
        arena.call(Core.XpathExpressionDestroyFrame) { expression = this@SpikeValue.expression }
        arena.call(Core.ProcessorDestroyFrame) { processor = this@SpikeValue.processor }
    }
}

/** An output stream whose state is [target], so that its writes run in Kotlin. */
private fun kotlinStream(arena: CoreArena, target: CoreTarget): Core.OutputStream =
    arena.allocate(Core.OutputStream).apply {
        state = target.address
        operations = Native.coreOperations(CoreOperations.OUTPUT_STREAM)
    }

/** Callbacks that answer writes with [write]. */
private fun writes(write: (ByteArray) -> Unit) = CoreCallbacks { callback, address ->
    assertEquals(CoreCallback.OUTPUT_STREAM_OPERATIONS_WRITE, callback)
    val frame = Core.OutputStreamOperationsWriteFrame.of(address)
    write(frame.bytes.toByteArray())
    frame.returned = OK
}

/** A core processor with the features of the library and [resolver]. */
private fun coreProcessor(resolver: Resolver?, failingAllocationNumber: Long = 0) = CoreProcessor(
    CoreProcessorConfiguration(
        resolver = resolver,
        features = Sxml.features,
        collationData = { null },
        failingAllocationNumber = failingAllocationNumber,
        locations = CoreEnum.SourceLocationPolicy.AUTOMATIC,
        stepLimit = 0,
    ),
)

/** Evaluates [expression] on [processor] and serializes it as text, or
 *  throws the call's failure. */
private fun evaluateText(processor: CoreProcessor, expression: String): String = CoreArena().use { arena ->
    val record = arena.allocate(Core.ErrorRecord)
    val slot = arena.allocate(8)
    val compile = arena.call(Core.XpathExpressionCreateFrame) {
        allocator.copyFrom(processor.allocator)
        configuration = arena.allocate(Core.XpathExpressionConfiguration).apply {
            this.processor = processor.processor
            arena.put(expressionText, expression)
            errorRecord = record.coreAddress
        }.coreAddress
        this.expression = slot.address
    }
    if (compile.returned != OK) throw processor.failure(compile.returned, record)
    val compiled = slot.buffer.getLong(0)
    try {
        val value = arena.allocate(Core.Sequence)
        val evaluate = arena.call(Core.XpathExpressionEvaluateFrame) {
            this.expression = compiled
            request = arena.allocate(Core.XpathEvaluationRequest).apply { errorRecord = record.coreAddress }.coreAddress
            result = value.coreAddress
        }
        if (evaluate.returned != OK) throw processor.failure(evaluate.returned, record)
        val written = ByteArrayOutputStream()
        CoreTarget(arena, writes { written.write(it) }).use { target ->
            val serialize = arena.call(Core.SerializeSequenceFrame) {
                itemHeap = processor.itemHeap
                request = arena.allocate(Core.SerializationRequest).apply {
                    this.value.copyFrom(value)
                    serializationParameters.serializationMethod = CoreEnum.SerializationMethod.TEXT
                }.coreAddress
                outputStream.copyFrom(kotlinStream(arena, target))
            }
            arena.call(Core.SequenceReleaseFrame) { sequence.copyFrom(value) }
            if (serialize.returned != OK) throw processor.failure(serialize.returned, null)
        }
        written.toString(Charsets.UTF_8)
    } finally {
        arena.call(Core.XpathExpressionDestroyFrame) { this.expression = compiled }
    }
}

/** Order documents by URI, one of them streamed a byte at a time. */
private val orders = Resolver { request ->
    when (request.absoluteUri) {
        "urn:order:1" -> Resource.Text("<order><item qty='2'/><item qty='3'/></order>")
        "urn:order:2" -> Resource.Chunks("<order><item qty='5'/></order>".encodeToByteArray().map { byteArrayOf(it) }.asSequence())
        "urn:order:broken" -> throw IllegalStateException("the order service is down")
        else -> null
    }
}

val coreProcessorSuites: List<TestSuite> = listOf(
    describe("a processor over core") {
        test("answers fn:doc from the resolver, whole and streamed") {
            coreProcessor(orders).use { processor ->
                assertEquals("5", evaluateText(processor, "sum(doc('urn:order:1')//@qty)"))
                assertEquals("5", evaluateText(processor, "sum(doc('urn:order:2')//@qty)"))
            }
        }

        test("reads a static error's code and location from the error record") {
            coreProcessor(null).use { processor ->
                val error = assertFailsWith<SxmlException> { evaluateText(processor, "1 +") }
                assertEquals(Status.STATIC_ERROR, error.status)
                assertEquals("err:XPST0003", error.code)
                assertEquals(1, error.lineNumber)
            }
        }

        test("binds its features' prefixes") {
            coreProcessor(null).use { processor ->
                assertEquals("urn:sxml:lex", evaluateText(processor, "namespace-uri-from-QName(xs:QName('lex:x'))"))
            }
        }

        test("rethrows what the resolver threw, and has no document without an answer") {
            coreProcessor(orders).use { processor ->
                val thrown = assertFailsWith<IllegalStateException> { evaluateText(processor, "doc('urn:order:broken')") }
                assertEquals("the order service is down", thrown.message)
                assertEquals("FODC0002", assertFailsWith<SxmlException> {
                    evaluateText(processor, "doc('urn:order:3')")
                }.codeLocalName)
            }
        }

        test("leaves nothing allocated, and fails cleanly out of memory") {
            assertEquals(0L, coreProcessor(orders).destroy())
            // Fail each allocation in turn until the whole run succeeds.
            var failing = 1L
            while (true) {
                val processor = try {
                    coreProcessor(orders, failing)
                } catch (exception: SxmlException) {
                    assertEquals(Status.OUT_OF_MEMORY, exception.status)
                    failing += 1
                    continue
                }
                val succeeded = try {
                    assertEquals("5", evaluateText(processor, "sum(doc('urn:order:2')//@qty)"))
                    true
                } catch (exception: SxmlException) {
                    assertEquals(Status.OUT_OF_MEMORY, exception.status)
                    false
                }
                assertEquals(0L, processor.destroy(), "allocation $failing leaked")
                if (succeeded) break
                failing += 1
                assertTrue(failing < 100_000, "the run never succeeded")
            }
            assertTrue(failing > 1)
        }
    },
)

val coreCallSuites: List<TestSuite> = listOf(
    describe("calls into core through sxml_call") {
        test("runs the spike path into an output buffer") {
            CoreArena().use { arena ->
                val spike = SpikeValue(arena)
                val bufferSlot = arena.allocate(8)
                val make = arena.call(Core.OutputBufferCreateFrame) {
                    allocator.copyFrom(spike.allocator)
                    configuration = arena.allocate(Core.OutputBufferConfiguration)
                        .apply { allocator.copyFrom(spike.allocator) }.coreAddress
                    outputBuffer = bufferSlot.address
                }
                assertEquals(OK, make.returned)
                val buffer = bufferSlot.buffer.getLong(0)
                val stream = arena.call(Core.OutputBufferAsOutputStreamFrame) { outputBuffer = buffer }.returned
                assertEquals(OK, spike.serialize(stream))
                val bytes = arena.call(Core.OutputBufferGetBytesFrame) { outputBuffer = buffer }.returned
                assertEquals("35", bytes.toByteArray().toString(Charsets.UTF_8))
                arena.call(Core.OutputBufferDestroyFrame) { outputBuffer = buffer }
                spike.release()
            }
        }

        test("serializes into a Kotlin output stream through callbacks") {
            CoreArena().use { arena ->
                val spike = SpikeValue(arena)
                val written = ByteArrayOutputStream()
                CoreTarget(arena, writes { written.write(it) }).use { target ->
                    assertEquals(OK, spike.serialize(kotlinStream(arena, target)))
                    assertEquals(null, target.failure)
                }
                assertEquals("35", written.toString(Charsets.UTF_8))
                spike.release()
            }
        }

        test("fails the call when a callback throws, and keeps what it threw") {
            CoreArena().use { arena ->
                val spike = SpikeValue(arena)
                val thrown = IllegalStateException("the disk is full")
                CoreTarget(arena, writes { throw thrown }).use { target ->
                    assertNotEquals(OK, spike.serialize(kotlinStream(arena, target)))
                    assertTrue(target.failure === thrown)
                }
                spike.release()
            }
        }
    },
)
