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
