package dev.tinyactors.sxml

import kotlin.test.assertEquals
import kotlin.test.assertNotEquals

/*
 * The spike path (D342) through Native.coreCall alone: create a processor,
 * parse, compile and evaluate XPath, serialize into an output buffer and
 * release everything, every frame and struct laid out by CoreLayout.
 */

private const val OK = CoreEnum.Status.OK

val coreCallSuites: List<TestSuite> = listOf(
    describe("calls into core through sxml_call") {
        test("runs the spike path through frames") {
            CoreArena().use { arena ->
                val allocator = arena.allocate(CoreLayout.DefaultAllocatorFrame.SIZE_OF)
                arena.call(CoreFunction.DEFAULT_ALLOCATOR, allocator)
                val allocatorOffset = CoreLayout.DefaultAllocatorFrame.RETURNED
                val allocatorSize = CoreLayout.Allocator.SIZE_OF

                val configuration = arena.allocate(CoreLayout.ProcessorConfiguration.SIZE_OF)
                    .copy(allocator, allocatorOffset, CoreLayout.ProcessorConfiguration.ALLOCATOR, allocatorSize)
                val processorSlot = arena.allocate(8)
                val create = arena.allocate(CoreLayout.ProcessorCreateFrame.SIZE_OF)
                    .copy(allocator, allocatorOffset, CoreLayout.ProcessorCreateFrame.ALLOCATOR, allocatorSize)
                    .putLong(CoreLayout.ProcessorCreateFrame.CONFIGURATION, configuration.address)
                    .putLong(CoreLayout.ProcessorCreateFrame.PROCESSOR, processorSlot.address)
                arena.call(CoreFunction.PROCESSOR_CREATE, create)
                assertEquals(OK, create.getInt(CoreLayout.ProcessorCreateFrame.RETURNED))
                val processor = processorSlot.getLong(0)
                assertNotEquals(0L, processor)

                val (xml, xmlCount) = arena.text("<order><item qty=\"2\"/><item qty=\"3\"/></order>")
                val parseRequest = arena.allocate(CoreLayout.XmlParseRequest.SIZE_OF)
                    .putLong(CoreLayout.XmlParseRequest.INPUT + CoreLayout.ByteView.BYTES, xml)
                    .putLong(CoreLayout.XmlParseRequest.INPUT + CoreLayout.ByteView.BYTE_COUNT, xmlCount)
                val document = arena.allocate(CoreLayout.Item.SIZE_OF)
                val parse = arena.allocate(CoreLayout.ProcessorParseDocumentFrame.SIZE_OF)
                    .putLong(CoreLayout.ProcessorParseDocumentFrame.PROCESSOR, processor)
                    .putLong(CoreLayout.ProcessorParseDocumentFrame.REQUEST, parseRequest.address)
                    .putLong(CoreLayout.ProcessorParseDocumentFrame.DOCUMENT_NODE, document.address)
                arena.call(CoreFunction.PROCESSOR_PARSE_DOCUMENT, parse)
                assertEquals(OK, parse.getInt(CoreLayout.ProcessorParseDocumentFrame.RETURNED))

                val (text, textCount) = arena.text("sum(/order/item/@qty) * 7")
                val expressionConfiguration = arena.allocate(CoreLayout.XpathExpressionConfiguration.SIZE_OF)
                    .putLong(CoreLayout.XpathExpressionConfiguration.PROCESSOR, processor)
                    .putLong(CoreLayout.XpathExpressionConfiguration.EXPRESSION_TEXT + CoreLayout.ByteView.BYTES, text)
                    .putLong(CoreLayout.XpathExpressionConfiguration.EXPRESSION_TEXT + CoreLayout.ByteView.BYTE_COUNT, textCount)
                val expressionSlot = arena.allocate(8)
                val compile = arena.allocate(CoreLayout.XpathExpressionCreateFrame.SIZE_OF)
                    .copy(allocator, allocatorOffset, CoreLayout.XpathExpressionCreateFrame.ALLOCATOR, allocatorSize)
                    .putLong(CoreLayout.XpathExpressionCreateFrame.CONFIGURATION, expressionConfiguration.address)
                    .putLong(CoreLayout.XpathExpressionCreateFrame.EXPRESSION, expressionSlot.address)
                arena.call(CoreFunction.XPATH_EXPRESSION_CREATE, compile)
                assertEquals(OK, compile.getInt(CoreLayout.XpathExpressionCreateFrame.RETURNED))
                val expression = expressionSlot.getLong(0)

                val context = arena.allocate(CoreLayout.SequenceFromItemFrame.SIZE_OF)
                    .copy(document, 0, CoreLayout.SequenceFromItemFrame.ITEM, CoreLayout.Item.SIZE_OF)
                arena.call(CoreFunction.SEQUENCE_FROM_ITEM, context)
                val contextValue = CoreLayout.SequenceFromItemFrame.RETURNED
                val dynamic = CoreLayout.XpathEvaluationRequest.DYNAMIC_CONTEXT
                val evaluation = arena.allocate(CoreLayout.XpathEvaluationRequest.SIZE_OF)
                    .putByte(dynamic + CoreLayout.DynamicContextConfiguration.HAS_CONTEXT_VALUE, 1)
                    .copy(context, contextValue, dynamic + CoreLayout.DynamicContextConfiguration.CONTEXT_VALUE,
                        CoreLayout.Sequence.SIZE_OF)
                val value = arena.allocate(CoreLayout.Sequence.SIZE_OF)
                val evaluate = arena.allocate(CoreLayout.XpathExpressionEvaluateFrame.SIZE_OF)
                    .putLong(CoreLayout.XpathExpressionEvaluateFrame.EXPRESSION, expression)
                    .putLong(CoreLayout.XpathExpressionEvaluateFrame.REQUEST, evaluation.address)
                    .putLong(CoreLayout.XpathExpressionEvaluateFrame.RESULT, value.address)
                arena.call(CoreFunction.XPATH_EXPRESSION_EVALUATE, evaluate)
                assertEquals(OK, evaluate.getInt(CoreLayout.XpathExpressionEvaluateFrame.RETURNED))

                val bufferConfiguration = arena.allocate(CoreLayout.OutputBufferConfiguration.SIZE_OF)
                    .copy(allocator, allocatorOffset, CoreLayout.OutputBufferConfiguration.ALLOCATOR, allocatorSize)
                val bufferSlot = arena.allocate(8)
                val makeBuffer = arena.allocate(CoreLayout.OutputBufferCreateFrame.SIZE_OF)
                    .copy(allocator, allocatorOffset, CoreLayout.OutputBufferCreateFrame.ALLOCATOR, allocatorSize)
                    .putLong(CoreLayout.OutputBufferCreateFrame.CONFIGURATION, bufferConfiguration.address)
                    .putLong(CoreLayout.OutputBufferCreateFrame.OUTPUT_BUFFER, bufferSlot.address)
                arena.call(CoreFunction.OUTPUT_BUFFER_CREATE, makeBuffer)
                assertEquals(OK, makeBuffer.getInt(CoreLayout.OutputBufferCreateFrame.RETURNED))
                val buffer = bufferSlot.getLong(0)
                val stream = arena.allocate(CoreLayout.OutputBufferAsOutputStreamFrame.SIZE_OF)
                    .putLong(CoreLayout.OutputBufferAsOutputStreamFrame.OUTPUT_BUFFER, buffer)
                arena.call(CoreFunction.OUTPUT_BUFFER_AS_OUTPUT_STREAM, stream)
                val heap = arena.allocate(CoreLayout.ProcessorGetItemHeapFrame.SIZE_OF)
                    .putLong(CoreLayout.ProcessorGetItemHeapFrame.PROCESSOR, processor)
                arena.call(CoreFunction.PROCESSOR_GET_ITEM_HEAP, heap)
                val serialization = arena.allocate(CoreLayout.SerializationRequest.SIZE_OF)
                    .copy(value, 0, CoreLayout.SerializationRequest.VALUE, CoreLayout.Sequence.SIZE_OF)
                    .putInt(CoreLayout.SerializationRequest.SERIALIZATION_PARAMETERS +
                        CoreLayout.SerializationParameters.SERIALIZATION_METHOD, CoreEnum.SerializationMethod.TEXT)
                val serialize = arena.allocate(CoreLayout.SerializeSequenceFrame.SIZE_OF)
                    .putLong(CoreLayout.SerializeSequenceFrame.ITEM_HEAP, heap.getLong(CoreLayout.ProcessorGetItemHeapFrame.RETURNED))
                    .putLong(CoreLayout.SerializeSequenceFrame.REQUEST, serialization.address)
                    .copy(stream, CoreLayout.OutputBufferAsOutputStreamFrame.RETURNED,
                        CoreLayout.SerializeSequenceFrame.OUTPUT_STREAM, CoreLayout.OutputStream.SIZE_OF)
                arena.call(CoreFunction.SERIALIZE_SEQUENCE, serialize)
                assertEquals(OK, serialize.getInt(CoreLayout.SerializeSequenceFrame.RETURNED))
                val bytes = arena.allocate(CoreLayout.OutputBufferGetBytesFrame.SIZE_OF)
                    .putLong(CoreLayout.OutputBufferGetBytesFrame.OUTPUT_BUFFER, buffer)
                arena.call(CoreFunction.OUTPUT_BUFFER_GET_BYTES, bytes)
                val view = CoreLayout.OutputBufferGetBytesFrame.RETURNED
                val output = Native.coreView(bytes.getLong(view + CoreLayout.ByteView.BYTES),
                    bytes.getLong(view + CoreLayout.ByteView.BYTE_COUNT))
                val result = ByteArray(output.remaining()).also { output.get(it) }
                assertEquals("35", result.toString(Charsets.UTF_8))

                arena.call(CoreFunction.OUTPUT_BUFFER_DESTROY, arena.allocate(CoreLayout.OutputBufferDestroyFrame.SIZE_OF)
                    .putLong(CoreLayout.OutputBufferDestroyFrame.OUTPUT_BUFFER, buffer))
                arena.call(CoreFunction.SEQUENCE_RELEASE, arena.allocate(CoreLayout.SequenceReleaseFrame.SIZE_OF)
                    .copy(value, 0, CoreLayout.SequenceReleaseFrame.SEQUENCE, CoreLayout.Sequence.SIZE_OF))
                arena.call(CoreFunction.SEQUENCE_RELEASE, arena.allocate(CoreLayout.SequenceReleaseFrame.SIZE_OF)
                    .copy(context, contextValue, CoreLayout.SequenceReleaseFrame.SEQUENCE, CoreLayout.Sequence.SIZE_OF))
                arena.call(CoreFunction.XPATH_EXPRESSION_DESTROY, arena.allocate(CoreLayout.XpathExpressionDestroyFrame.SIZE_OF)
                    .putLong(CoreLayout.XpathExpressionDestroyFrame.EXPRESSION, expression))
                arena.call(CoreFunction.PROCESSOR_DESTROY, arena.allocate(CoreLayout.ProcessorDestroyFrame.SIZE_OF)
                    .putLong(CoreLayout.ProcessorDestroyFrame.PROCESSOR, processor))
            }
        }
    },
)
