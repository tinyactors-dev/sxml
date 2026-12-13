#include "bytecode_internal.h"
#include "ir_internal.h"
#include "program_internal.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/xdm.h"
#include "sxml/xml.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"
#include "test_runner.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static sxml_byte_view text_view(const char *literal) {
    return (sxml_byte_view){.bytes = (const uint8_t *)literal, .byte_count = strlen(literal)};
}

static sxml_processor *make_processor(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_processor_create(
                         allocator, &(sxml_processor_configuration){.allocator = allocator},
                         &processor) == SXML_STATUS_OK);
    return processor;
}

static sxml_output_buffer *make_output_buffer(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_output_buffer *output = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_output_buffer_create(
                         allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
                         &output) == SXML_STATUS_OK);
    return output;
}

static sxml_item parse_xml_document(sxml_test_state *state, sxml_processor *processor,
                                    const char *xml_text) {
    sxml_item document_node = {.representation = 0};
    SXML_TEST_EXPECT(
        state, sxml_processor_parse_document(
                   processor, &(sxml_xml_parse_request){.input = text_view(xml_text)},
                   &document_node) == SXML_STATUS_OK);
    return document_node;
}

static sxml_status serialize_sequence_text(sxml_processor *processor, sxml_sequence sequence,
                                           sxml_output_buffer *output) {
    sxml_output_buffer_clear(output);
    sxml_serialization_parameters parameters;
    memset(&parameters, 0, sizeof(parameters));
    parameters.serialization_method = SXML_SERIALIZATION_METHOD_TEXT;
    return sxml_serialize_sequence(
        sxml_processor_get_item_heap(processor),
        &(sxml_serialization_request){.value = sequence, .serialization_parameters = parameters},
        sxml_output_buffer_as_output_stream(output));
}

/* Compiles an XPath expression, detaches unit->expressions[] to prove the VM
   executes purely from linear register bytecode, and verifies the result. */
static void test_xpath_executes_without_ir_expressions(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = make_processor(state);
    sxml_item context_item = parse_xml_document(
        state, processor,
        "<orders>"
        "<order id='A100' status='paid'><amount>40</amount><amount>25</amount></order>"
        "<order id='A101' status='open'><amount>10</amount></order>"
        "<order id='A102' status='paid'><amount>80</amount></order>"
        "</orders>");

    const char *expression_text =
        "let $paid := /orders/order[@status = 'paid'] "
        "let $totals := $paid ! (let $sum := sum(amount) return if ($sum > 50) then @id || ':' || $sum else ()) "
        "return string-join($totals, ',')";

    sxml_xpath_expression *expression = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_REQUIRE(
        state,
        sxml_xpath_expression_create(
            allocator,
            &(sxml_xpath_expression_configuration){.processor = processor,
                                                   .expression_text = text_view(expression_text),
                                                   .source_name = text_view("paid-orders.xpath"),
                                                   .error_record = &error_record},
            &expression) == SXML_STATUS_OK);

    sxml_ir_unit *unit = (sxml_ir_unit *)sxml_xpath_expression_get_unit(expression);
    SXML_TEST_REQUIRE(state, unit != NULL && unit->bytecode != NULL);
    SXML_TEST_EXPECT(state, unit->bytecode->instruction_count > 1U);
    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, unit->bytecode) == SXML_STATUS_OK);

    sxml_ir_expression *saved_expressions = unit->expressions;
    const uint32_t saved_expression_count = unit->expression_count;
    unit->expressions = NULL;
    unit->expression_count = 0U;

    sxml_sequence result = sxml_sequence_empty();
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_evaluate(
            expression,
            &(sxml_xpath_evaluation_request){
                .dynamic_context = {.has_context_value = true,
                                    .context_value = sxml_sequence_from_item(context_item)},
                .error_record = &error_record},
            &result) == SXML_STATUS_OK);

    sxml_output_buffer *output = make_output_buffer(state);
    SXML_TEST_EXPECT(state, serialize_sequence_text(processor, result, output) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(output), text_view("A100:65,A102:80")));

    unit->expressions = saved_expressions;
    unit->expression_count = saved_expression_count;

    sxml_output_buffer_destroy(output);
    sxml_sequence_release(result);
    sxml_item_release(context_item);
    sxml_xpath_expression_destroy(expression);
    sxml_processor_destroy(processor);
}

/* Exercises XQuery functions, try/catch, sorting, and maps with unit->expressions detached. */
static void test_xquery_executes_without_ir_expressions(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = make_processor(state);

    const char *query_text =
        "declare function local:invoice-label($code as xs:string, $amount as xs:integer) as xs:string {"
        "  try { if ($amount < 0) then error(xs:QName('local:negative')) else $code || '=' || $amount }"
        "  catch local:negative { $code || '=invalid' }"
        "};"
        "let $entries := ("
        "  map { 'code': 'INV-2', 'amount': 30 },"
        "  map { 'code': 'INV-1', 'amount': -5 },"
        "  map { 'code': 'INV-3', 'amount': 15 }"
        ")"
        "return string-join("
        "  for $entry in $entries order by $entry?code return local:invoice-label($entry?code, $entry?amount),"
        "  ';'"
        ")";

    sxml_xquery_query *query = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_REQUIRE(
        state, sxml_xquery_query_create(
                   allocator,
                   &(sxml_xquery_query_configuration){.processor = processor,
                                                      .expression_text = text_view(query_text),
                                                      .source_name = text_view("invoices.xq"),
                                                      .error_record = &error_record},
                   &query) == SXML_STATUS_OK);

    sxml_ir_unit *unit = (sxml_ir_unit *)sxml_xquery_query_get_unit(query);
    SXML_TEST_REQUIRE(state, unit != NULL && unit->bytecode != NULL);
    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, unit->bytecode) == SXML_STATUS_OK);

    sxml_ir_expression *saved_expressions = unit->expressions;
    const uint32_t saved_expression_count = unit->expression_count;
    unit->expressions = NULL;
    unit->expression_count = 0U;

    sxml_sequence result = sxml_sequence_empty();
    SXML_TEST_EXPECT(state,
                     sxml_xquery_query_evaluate(
                         query, &(sxml_xquery_evaluation_request){.error_record = &error_record},
                         &result) == SXML_STATUS_OK);

    sxml_output_buffer *output = make_output_buffer(state);
    SXML_TEST_EXPECT(state, serialize_sequence_text(processor, result, output) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(output),
                                                  text_view("INV-1=invalid;INV-2=30;INV-3=15")));

    unit->expressions = saved_expressions;
    unit->expression_count = saved_expression_count;

    sxml_output_buffer_destroy(output);
    sxml_sequence_release(result);
    sxml_xquery_query_destroy(query);
    sxml_processor_destroy(processor);
}

/* Exercises XSLT templates and node construction purely from linear register bytecode. */
static void test_xslt_executes_without_ir_expressions(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = make_processor(state);
    sxml_item source_item = parse_xml_document(
        state, processor,
        "<tickets><ticket priority='high'>Checkout</ticket>"
        "<ticket priority='low'>Export</ticket></tickets>");

    const char *stylesheet_text =
        "<xsl:stylesheet version='4.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>"
        "<xsl:output method='text'/>"
        "<xsl:template match='tickets'><xsl:apply-templates select='ticket'/></xsl:template>"
        "<xsl:template match='ticket[@priority=\"high\"]'>[HIGH:<xsl:value-of select='.'/>]</xsl:template>"
        "<xsl:template match='ticket'>[NORM:<xsl:value-of select='.'/>]</xsl:template>"
        "</xsl:stylesheet>";

    sxml_xslt_stylesheet *stylesheet = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_REQUIRE(
        state,
        sxml_xslt_stylesheet_create(
            allocator,
            &(sxml_xslt_stylesheet_configuration){
                .processor = processor,
                .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                .principal_module_text = text_view(stylesheet_text),
                .source_name = text_view("tickets.xsl"),
                .error_record = &error_record},
            &stylesheet) == SXML_STATUS_OK);

    sxml_xslt_stylesheet_snapshot snapshot = {0};
    sxml_xslt_stylesheet_get_snapshot(stylesheet, &snapshot);
    sxml_ir_unit *unit = (sxml_ir_unit *)snapshot.unit;
    SXML_TEST_REQUIRE(state, unit != NULL && unit->bytecode != NULL);
    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, unit->bytecode) == SXML_STATUS_OK);

    sxml_ir_expression *saved_expressions = unit->expressions;
    const uint32_t saved_expression_count = unit->expression_count;
    unit->expressions = NULL;
    unit->expression_count = 0U;

    sxml_output_buffer *output = make_output_buffer(state);
    sxml_sequence principal = sxml_sequence_empty();
    SXML_TEST_EXPECT(
        state,
        sxml_xslt_stylesheet_transform(
            stylesheet,
            &(sxml_xslt_transformation_request){
                .invocation_kind = SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES,
                .initial_match_selection = sxml_sequence_from_item(source_item),
                .has_initial_match_selection = true,
                .result_delivery = SXML_XSLT_RESULT_DELIVERY_SERIALIZED,
                .output_stream = sxml_output_buffer_as_output_stream(output),
                .error_record = &error_record},
            &principal) == SXML_STATUS_OK);
    sxml_sequence_release(principal);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(output),
                                                  text_view("[HIGH:Checkout][NORM:Export]")));

    unit->expressions = saved_expressions;
    unit->expression_count = saved_expression_count;

    sxml_output_buffer_destroy(output);
    sxml_item_release(source_item);
    sxml_xslt_stylesheet_destroy(stylesheet);
    sxml_processor_destroy(processor);
}

/* Verifies sxml_bytecode_verify rejects corrupted opcodes, jump targets,
   destination slots, descriptor bounds, non-terminating slices, and unsorted spans. */
static void test_verifier_rejects_corrupt_bytecode(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = make_processor(state);

    sxml_xpath_expression *expression = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_REQUIRE(
        state,
        sxml_xpath_expression_create(
            allocator,
            &(sxml_xpath_expression_configuration){
                .processor = processor,
                .expression_text =
                    text_view("let $amount := 40 return if ($amount > 10) then $amount + 5 else 0"),
                .source_name = text_view("corrupt.xpath"),
                .error_record = &error_record},
            &expression) == SXML_STATUS_OK);

    sxml_ir_unit *unit = (sxml_ir_unit *)sxml_xpath_expression_get_unit(expression);
    sxml_bytecode_program *program = unit->bytecode;
    SXML_TEST_REQUIRE(state, program != NULL && program->instruction_count >= 4U);
    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) == SXML_STATUS_OK);

    /* 1. Invalid opcode. */
    const sxml_bytecode_instruction original_first = program->instructions[1U];
    program->instructions[1U].opcode = SXML_BYTECODE_OPCODE_COUNT;
    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) != SXML_STATUS_OK);
    program->instructions[1U] = original_first;

    /* 2. Out-of-bounds destination slot. */
    program->instructions[1U].destination = (uint16_t)(unit->functions[1U].slot_count + 5U);
    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) != SXML_STATUS_OK);
    program->instructions[1U] = original_first;

    /* 3. Out-of-bounds binary descriptor index. */
    for (uint32_t instruction_index = 1U; instruction_index < program->instruction_count;
         instruction_index += 1U) {
        if (program->instructions[instruction_index].opcode == SXML_BYTECODE_BINARY) {
            const uint32_t saved_operand = program->instructions[instruction_index].operand;
            program->instructions[instruction_index].operand = program->binary_count;
            SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) != SXML_STATUS_OK);
            program->instructions[instruction_index].operand = saved_operand;
            break;
        }
    }

    /* 4. Backward and out-of-bounds branch targets. */
    for (uint32_t instruction_index = 1U; instruction_index < program->instruction_count;
         instruction_index += 1U) {
        if (program->instructions[instruction_index].opcode == SXML_BYTECODE_JUMP_IF_FALSE_SLOT) {
            const uint32_t saved_target = program->instructions[instruction_index].operand;
            program->instructions[instruction_index].operand = instruction_index;
            SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) != SXML_STATUS_OK);
            program->instructions[instruction_index].operand = program->instruction_count;
            SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) != SXML_STATUS_OK);
            program->instructions[instruction_index].operand = saved_target;
            break;
        }
    }

    /* 5. Non-terminating final instruction in function slice. */
    const uint32_t last_pc =
        program->functions[1U].first_pc + program->functions[1U].instruction_count - 1U;
    const sxml_bytecode_instruction original_last = program->instructions[last_pc];
    program->instructions[last_pc] = (sxml_bytecode_instruction){
        .opcode = SXML_BYTECODE_LOAD_ATOM, .flags = 0U, .destination = 1U, .operand = 0U};
    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) != SXML_STATUS_OK);
    program->instructions[last_pc] = original_last;

    /* 6. Unsorted source span table. */
    if (program->span_count >= 2U) {
        const sxml_bytecode_span_entry saved_span = program->spans[0U];
        program->spans[0U].pc = program->spans[1U].pc;
        SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) != SXML_STATUS_OK);
        program->spans[0U] = saved_span;
    }

    SXML_TEST_EXPECT(state, sxml_bytecode_verify(unit, program) == SXML_STATUS_OK);

    sxml_xpath_expression_destroy(expression);
    sxml_processor_destroy(processor);
}

static const sxml_test_case bytecode_test_cases[] = {
    {.name = "xpath_executes_without_ir_expressions",
     .function = test_xpath_executes_without_ir_expressions},
    {.name = "xquery_executes_without_ir_expressions",
     .function = test_xquery_executes_without_ir_expressions},
    {.name = "xslt_executes_without_ir_expressions",
     .function = test_xslt_executes_without_ir_expressions},
    {.name = "verifier_rejects_corrupt_bytecode",
     .function = test_verifier_rejects_corrupt_bytecode},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){.name = "bytecode",
                           .cases = bytecode_test_cases,
                           .case_count = SXML_TEST_COUNT(bytecode_test_cases)},
        (sxml_test_command_line){.argument_count = argument_count, .arguments = arguments});
}
