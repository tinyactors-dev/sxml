/*
 * Tests for sxml_call, generated from api.xml (bindings/host/sxml_call.h; D342), driven as
 * a binding that cannot call C directly drives it: every call is a frame
 * and sxml_call. The spike path creates a processor, parses, compiles
 * and evaluates XPath, serializes into an output buffer and releases
 * everything; the debug build's sanitizers report what it leaks.
 */
#include "sxml_call.h"

#include "test_runner.h"

#include <stdint.h>
#include <string.h>

#define TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

/* Calls through sxml_call; the function's own status is in the frame. */
static bool call_function(uint32_t function, void *frame) {
    return sxml_call(function, frame) == SXML_STATUS_OK;
}

/* What a binding's output stream compares its writes with: the expected
   text, how much of it came, and whether anything else came. */
typedef struct expected_output {
    sxml_byte_view text;
    size_t matched_byte_count;
    uint32_t write_count;
    bool differs;
} expected_output;

/* An upcall as a binding writes one: answers the callbacks of its
   target's object, an expected_output. */
static void compare_output(const sxml_call_target *target, uint32_t callback, void *frame) {
    expected_output *expected = target->object;
    if (callback != SXML_CALLBACK_OUTPUT_STREAM_OPERATIONS_WRITE) {
        expected->differs = true;
        return;
    }
    sxml_output_stream_operations_write_frame *write = frame;
    const size_t left = expected->text.byte_count - expected->matched_byte_count;
    if (write->bytes.byte_count > left ||
        (write->bytes.byte_count > 0 &&
         memcmp(write->bytes.bytes, expected->text.bytes + expected->matched_byte_count,
                write->bytes.byte_count) != 0)) {
        expected->differs = true;
    } else {
        expected->matched_byte_count += write->bytes.byte_count;
    }
    expected->write_count++;
    write->returned = SXML_STATUS_OK;
}

/* An upcall that answers nothing, as when the binding's callback threw. */
static void ignore_callback(const sxml_call_target *target, uint32_t callback, void *frame) {
    (void)target;
    (void)callback;
    (void)frame;
}

static void test_spike_path_runs_through_frames(sxml_test_state *state) {
    sxml_default_allocator_frame allocator = {0};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_DEFAULT_ALLOCATOR, &allocator));

    sxml_processor *processor = NULL;
    sxml_processor_create_frame create = {
        .allocator = allocator.returned,
        .configuration = &(sxml_processor_configuration){.allocator = allocator.returned},
        .processor = &processor};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_PROCESSOR_CREATE, &create));
    SXML_TEST_REQUIRE(state, create.returned == SXML_STATUS_OK);

    sxml_item document = {0};
    sxml_processor_parse_document_frame parse = {
        .processor = processor,
        .request = &(sxml_xml_parse_request){
            .input = TEXT("<order><item qty=\"2\"/><item qty=\"3\"/></order>")},
        .document_node = &document};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_PROCESSOR_PARSE_DOCUMENT, &parse));
    SXML_TEST_REQUIRE(state, parse.returned == SXML_STATUS_OK);

    sxml_xpath_expression *expression = NULL;
    sxml_xpath_expression_create_frame compile = {
        .allocator = allocator.returned,
        .configuration = &(sxml_xpath_expression_configuration){
            .processor = processor, .expression_text = TEXT("sum(/order/item/@qty) * 7")},
        .expression = &expression};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_XPATH_EXPRESSION_CREATE, &compile));
    SXML_TEST_REQUIRE(state, compile.returned == SXML_STATUS_OK);

    sxml_sequence_from_item_frame context = {.item = document};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_SEQUENCE_FROM_ITEM, &context));
    sxml_sequence value = {0};
    sxml_xpath_expression_evaluate_frame evaluate = {
        .expression = expression,
        .request = &(sxml_xpath_evaluation_request){
            .dynamic_context = {.has_context_value = true, .context_value = context.returned}},
        .result = &value};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_XPATH_EXPRESSION_EVALUATE, &evaluate));
    SXML_TEST_REQUIRE(state, evaluate.returned == SXML_STATUS_OK);

    sxml_output_buffer *buffer = NULL;
    sxml_output_buffer_create_frame make_buffer = {
        .allocator = allocator.returned,
        .configuration = &(sxml_output_buffer_configuration){.allocator = allocator.returned},
        .output_buffer = &buffer};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_OUTPUT_BUFFER_CREATE, &make_buffer));
    SXML_TEST_REQUIRE(state, make_buffer.returned == SXML_STATUS_OK);
    sxml_output_buffer_as_output_stream_frame stream = {.output_buffer = buffer};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_OUTPUT_BUFFER_AS_OUTPUT_STREAM, &stream));
    sxml_processor_get_item_heap_frame heap = {.processor = processor};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_PROCESSOR_GET_ITEM_HEAP, &heap));
    sxml_serialize_sequence_frame serialize = {
        .item_heap = heap.returned,
        .request = &(sxml_serialization_request){
            .value = value,
            .serialization_parameters = {.serialization_method = SXML_SERIALIZATION_METHOD_TEXT}},
        .output_stream = stream.returned};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_SERIALIZE_SEQUENCE, &serialize));
    SXML_TEST_EXPECT(state, serialize.returned == SXML_STATUS_OK);
    sxml_output_buffer_get_bytes_frame bytes = {.output_buffer = buffer};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_OUTPUT_BUFFER_GET_BYTES, &bytes));
    SXML_TEST_EXPECT(state, bytes.returned.byte_count == 2 &&
                                memcmp(bytes.returned.bytes, "35", 2) == 0);

    /* Again into a stream whose writes run the binding's upcall. */
    const void *operations = NULL;
    SXML_TEST_REQUIRE(state, sxml_call_operations(SXML_OPERATIONS_OUTPUT_STREAM, &operations) ==
                                 SXML_STATUS_OK);
    expected_output expected = {.text = TEXT("35")};
    sxml_call_target target = {.upcall = compare_output, .object = &expected};
    serialize.output_stream = (sxml_output_stream){.state = &target, .operations = operations};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_SERIALIZE_SEQUENCE, &serialize));
    SXML_TEST_EXPECT(state, serialize.returned == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, !expected.differs && expected.write_count > 0 &&
                                expected.matched_byte_count == expected.text.byte_count);

    /* A callback the binding does not answer fails the call. */
    sxml_call_target silent = {.upcall = ignore_callback};
    serialize.output_stream = (sxml_output_stream){.state = &silent, .operations = operations};
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_SERIALIZE_SEQUENCE, &serialize));
    SXML_TEST_EXPECT(state, serialize.returned != SXML_STATUS_OK);

    /* A binding writes to core's own stream through its table: the bytes
       follow those the first serialization wrote. */
    sxml_output_stream_operations_write_frame write = {.state = stream.returned.state,
                                                       .bytes = TEXT("!")};
    SXML_TEST_REQUIRE(state, sxml_call_through(SXML_CALLBACK_OUTPUT_STREAM_OPERATIONS_WRITE,
                                               stream.returned.operations,
                                               &write) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, write.returned == SXML_STATUS_OK);
    SXML_TEST_REQUIRE(state, call_function(SXML_FUNCTION_OUTPUT_BUFFER_GET_BYTES, &bytes));
    SXML_TEST_EXPECT(state, bytes.returned.byte_count == 3 &&
                                memcmp(bytes.returned.bytes, "35!", 3) == 0);

    /* Through a generated table, the call reaches the binding's upcall. */
    expected_output again = {.text = TEXT("!")};
    sxml_call_target answering = {.upcall = compare_output, .object = &again};
    write = (sxml_output_stream_operations_write_frame){.state = &answering, .bytes = TEXT("!")};
    SXML_TEST_REQUIRE(state, sxml_call_through(SXML_CALLBACK_OUTPUT_STREAM_OPERATIONS_WRITE,
                                               operations, &write) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, write.returned == SXML_STATUS_OK && !again.differs &&
                                again.matched_byte_count == 1);

    sxml_output_buffer_destroy_frame drop_buffer = {.output_buffer = buffer};
    SXML_TEST_EXPECT(state, call_function(SXML_FUNCTION_OUTPUT_BUFFER_DESTROY, &drop_buffer));
    sxml_sequence_release_frame drop_value = {.sequence = value};
    SXML_TEST_EXPECT(state, call_function(SXML_FUNCTION_SEQUENCE_RELEASE, &drop_value));
    sxml_sequence_release_frame drop_context = {.sequence = context.returned};
    SXML_TEST_EXPECT(state, call_function(SXML_FUNCTION_SEQUENCE_RELEASE, &drop_context));
    sxml_xpath_expression_destroy_frame drop_expression = {.expression = expression};
    SXML_TEST_EXPECT(state, call_function(SXML_FUNCTION_XPATH_EXPRESSION_DESTROY, &drop_expression));
    sxml_processor_destroy_frame drop_processor = {.processor = processor};
    SXML_TEST_EXPECT(state, call_function(SXML_FUNCTION_PROCESSOR_DESTROY, &drop_processor));
}

static void test_call_refuses_an_unknown_function(sxml_test_state *state) {
    sxml_default_allocator_frame frame = {0};
    SXML_TEST_EXPECT(state, sxml_call(SXML_FUNCTION_COUNT, &frame) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, sxml_call(SXML_FUNCTION_DEFAULT_ALLOCATOR, NULL) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    const void *operations = NULL;
    SXML_TEST_EXPECT(state, sxml_call_operations(SXML_OPERATIONS_COUNT, &operations) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    const sxml_output_stream_operations unset = {0};
    sxml_output_stream_operations_write_frame write = {0};
    SXML_TEST_EXPECT(state, sxml_call_through(SXML_CALLBACK_COUNT, &unset, &write) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, sxml_call_through(SXML_CALLBACK_OUTPUT_STREAM_OPERATIONS_WRITE,
                                              &unset, &write) == SXML_STATUS_INVALID_ARGUMENT);
}

static const sxml_test_case call_test_cases[] = {
    {.name = "spike_path_runs_through_frames", .function = test_spike_path_runs_through_frames},
    {.name = "call_refuses_an_unknown_function",
     .function = test_call_refuses_an_unknown_function},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){.name = "call",
                           .cases = call_test_cases,
                           .case_count = SXML_TEST_COUNT(call_test_cases)},
        (sxml_test_command_line){.argument_count = argument_count, .arguments = arguments});
}
