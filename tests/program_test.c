#include "program_internal.h"
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/processor.h"
#include "sxml/program.h"
#include "sxml/serialize.h"
#include "sxml/tree.h"
#include "sxml/types.h"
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

static sxml_byte_view view_from_c_string(const char *text) {
    return (sxml_byte_view){.bytes = (const uint8_t *)text, .byte_count = strlen(text)};
}

/* Pre-populates a loader processor's name pool and type registry with extra
   entries so every relocated URI, prefix, name, and type gets a different
   numeric identifier than in the compiling processor. */
static void shift_processor_identifiers(sxml_test_state *state, sxml_processor *processor) {
    sxml_name_pool *name_pool = sxml_processor_get_name_pool(processor);
    sxml_type_registry *type_registry = sxml_processor_get_type_registry(processor);
    static const char *const extra_uris[4] = {
        "urn:shift:alpha", "urn:shift:beta", "urn:shift:gamma", "urn:shift:delta"};
    static const char *const extra_prefixes[4] = {"s0", "s1", "s2", "s3"};
    static const char *const extra_locals[6] = {
        "padding-zero", "padding-one", "padding-two", "padding-three", "padding-four", "padding-five"};
    sxml_namespace_uri_identifier uri = {0};
    for (size_t uri_index = 0; uri_index < 4U; uri_index += 1U) {
        SXML_TEST_EXPECT(state,
                         sxml_name_pool_intern_namespace_uri(
                             name_pool, view_from_c_string(extra_uris[uri_index]), &uri) ==
                             SXML_STATUS_OK);
    }
    sxml_namespace_prefix_identifier prefix = {0};
    for (size_t prefix_index = 0; prefix_index < 4U; prefix_index += 1U) {
        SXML_TEST_EXPECT(state,
                         sxml_name_pool_intern_namespace_prefix(
                             name_pool, view_from_c_string(extra_prefixes[prefix_index]), &prefix) ==
                             SXML_STATUS_OK);
    }
    sxml_name_identifier name = {0};
    for (size_t name_index = 0; name_index < 6U; name_index += 1U) {
        SXML_TEST_EXPECT(state,
                         sxml_name_pool_intern_name(
                             name_pool,
                             &(sxml_name_request){.namespace_uri = uri,
                                                  .local_name = view_from_c_string(
                                                      extra_locals[name_index])},
                             &name) == SXML_STATUS_OK);
    }
    sxml_type_identifier dummy_type = {0};
    SXML_TEST_EXPECT(
        state, sxml_type_registry_register_item_type(
                   type_registry,
                   &(sxml_type_description){
                       .variety = SXML_TYPE_VARIETY_NODE_TEST,
                       .variety_details = {
                           .node_test = {.node_kind = SXML_NODE_KIND_ELEMENT,
                                         .name_test = {.name_test_kind =
                                                           SXML_NAME_TEST_KIND_EXPANDED_NAME,
                                                       .expanded_name = name}}}},
                   &dummy_type) == SXML_STATUS_OK);
}

static sxml_processor *make_processor(sxml_test_state *state, sxml_allocator allocator) {
    sxml_processor *processor = NULL;
    const sxml_status status = sxml_processor_create(
        allocator, &(sxml_processor_configuration){.allocator = allocator}, &processor);
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK && processor != NULL);
    return processor;
}

static sxml_processor *make_full_text_processor(sxml_test_state *state, sxml_allocator allocator) {
    sxml_optional_feature full_text = sxml_full_text_feature();
    sxml_processor *processor = NULL;
    const sxml_status status = sxml_processor_create(
        allocator,
        &(sxml_processor_configuration){
            .allocator = allocator,
            .optional_features = {.optional_features = &full_text, .optional_feature_count = 1U}},
        &processor);
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK && processor != NULL);
    return processor;
}

static sxml_item parse_xml_document(sxml_test_state *state, sxml_processor *processor,
                                    const char *xml_text) {
    sxml_item document_node = {.representation = 0};
    const sxml_status status = sxml_processor_parse_document(
        processor, &(sxml_xml_parse_request){.input = view_from_c_string(xml_text)}, &document_node);
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
    return document_node;
}

static sxml_status serialize_sequence_adaptive(sxml_processor *processor, sxml_sequence sequence,
                                               sxml_output_buffer *buffer) {
    sxml_output_buffer_clear(buffer);
    sxml_serialization_parameters parameters;
    memset(&parameters, 0, sizeof(parameters));
    parameters.serialization_method = SXML_SERIALIZATION_METHOD_ADAPTIVE;
    return sxml_serialize_sequence(
        sxml_processor_get_item_heap(processor),
        &(sxml_serialization_request){.value = sequence, .serialization_parameters = parameters},
        sxml_output_buffer_as_output_stream(buffer));
}

static sxml_output_buffer *make_output_buffer(sxml_test_state *state, sxml_allocator allocator) {
    sxml_output_buffer *buffer = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_output_buffer_create(allocator,
                                               &(sxml_output_buffer_configuration){
                                                   .allocator = allocator},
                                               &buffer) == SXML_STATUS_OK);
    return buffer;
}

/* ----------------------------------------------------- XPath round-trip */

typedef struct xpath_round_trip_case {
    const char *expression_text;
    const char *xml_text;
    const char *static_base_uri;
} xpath_round_trip_case;

static void check_xpath_round_trip(sxml_test_state *state, const xpath_round_trip_case *test_case) {
    const char *expression_text = test_case->expression_text;
    const char *xml_text = test_case->xml_text;
    const char *static_base_uri = test_case->static_base_uri;
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *compiler_processor = make_processor(state, allocator);
    sxml_processor *loader_processor = make_processor(state, allocator);
    shift_processor_identifiers(state, loader_processor);

    sxml_xpath_expression *original = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    const sxml_status compile_status = sxml_xpath_expression_create(
        allocator,
        &(sxml_xpath_expression_configuration){
            .processor = compiler_processor,
            .expression_text = view_from_c_string(expression_text),
            .source_name = SXML_BYTE_VIEW_FROM_LITERAL("order-check.xpath"),
            .static_context = {.static_base_uri = static_base_uri != NULL
                                                      ? view_from_c_string(static_base_uri)
                                                      : (sxml_byte_view){.bytes = NULL,
                                                                         .byte_count = 0}},
            .error_record = &error_record},
        &original);
    SXML_TEST_EXPECT(state, compile_status == SXML_STATUS_OK);

    sxml_output_buffer *image_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_save(original,
                                          sxml_output_buffer_as_output_stream(image_buffer)) ==
                   SXML_STATUS_OK);

    const sxml_byte_view image_bytes = sxml_output_buffer_get_bytes(image_buffer);
    SXML_TEST_EXPECT(state, sxml_program_image_has_magic(image_bytes));
    sxml_program_header_info header_info;
    memset(&header_info, 0, sizeof(header_info));
    SXML_TEST_EXPECT(state, sxml_program_image_inspect(image_bytes, &header_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, header_info.language == SXML_PROGRAM_LANGUAGE_XPATH);
    SXML_TEST_EXPECT(state, header_info.code_format == SXML_PROGRAM_CODE_FORMAT_BYTECODE);
    SXML_TEST_EXPECT(state, header_info.format_version == 1U);

    sxml_xpath_expression *loaded = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_xpath_expression_load(
                         allocator,
                         &(sxml_program_load_request){.processor = loader_processor,
                                                      .image_bytes = image_bytes},
                         &loaded) == SXML_STATUS_OK);
    const sxml_ir_unit *loaded_unit = sxml_xpath_expression_get_unit(loaded);
    SXML_TEST_EXPECT(state, loaded_unit != NULL && loaded_unit->bytecode != NULL &&
                                loaded_unit->expressions == NULL &&
                                loaded_unit->expression_count == 0U);

    sxml_item compiler_root = {.representation = 0};
    sxml_item loader_root = {.representation = 0};
    if (xml_text != NULL) {
        compiler_root = parse_xml_document(state, compiler_processor, xml_text);
        loader_root = parse_xml_document(state, loader_processor, xml_text);
    }

    sxml_sequence original_result = sxml_sequence_empty();
    sxml_sequence loaded_result = sxml_sequence_empty();
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_evaluate(
                   original,
                   &(sxml_xpath_evaluation_request){
                       .dynamic_context = {.has_context_value = xml_text != NULL,
                                           .context_value = xml_text != NULL
                                                                ? sxml_sequence_from_item(compiler_root)
                                                                : sxml_sequence_empty()}},
                   &original_result) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_evaluate(
                   loaded,
                   &(sxml_xpath_evaluation_request){
                       .dynamic_context = {.has_context_value = xml_text != NULL,
                                           .context_value = xml_text != NULL
                                                                ? sxml_sequence_from_item(loader_root)
                                                                : sxml_sequence_empty()}},
                   &loaded_result) == SXML_STATUS_OK);

    sxml_output_buffer *expected_out = make_output_buffer(state, allocator);
    sxml_output_buffer *actual_out = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(state, serialize_sequence_adaptive(compiler_processor, original_result,
                                                        expected_out) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, serialize_sequence_adaptive(loader_processor, loaded_result, actual_out) ==
                   SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(expected_out),
                                                  sxml_output_buffer_get_bytes(actual_out)));

    sxml_sequence_release(original_result);
    sxml_sequence_release(loaded_result);
    if (xml_text != NULL) {
        sxml_item_release(compiler_root);
        sxml_item_release(loader_root);
    }
    sxml_output_buffer_destroy(expected_out);
    sxml_output_buffer_destroy(actual_out);
    sxml_output_buffer_destroy(image_buffer);
    sxml_xpath_expression_destroy(original);
    sxml_xpath_expression_destroy(loaded);
    sxml_processor_destroy(compiler_processor);
    sxml_processor_destroy(loader_processor);
}

static void test_xpath_round_trip(sxml_test_state *state) {
    static const char *const order_xml =
        "<orders>"
        "  <order id='o1' status='paid'><item price='12.50' qty='2'/><item price='5.00' qty='1'/></order>"
        "  <order id='o2' status='pending'><item price='99.00' qty='1'/></order>"
        "  <order id='o3' status='paid'><item price='7.25' qty='4'/></order>"
        "</orders>";
    check_xpath_round_trip(
        state,
        &(xpath_round_trip_case){
            .expression_text =
                "sum(/orders/order[@status = 'paid']/item ! (xs:decimal(@price) * xs:integer(@qty)))",
            .xml_text = order_xml,
            .static_base_uri = NULL});
    check_xpath_round_trip(
        state,
        &(xpath_round_trip_case){
            .expression_text =
                "let $f := fn:upper-case#1, $m := map { 'sku': ['a1', 'b2'], 'total': 42 } "
                "return ($f($m?sku?2), count(1 to 5), fn:static-base-uri(), xs:date('2026-12-10') + xs:dayTimeDuration('P2D'))",
            .xml_text = NULL,
            .static_base_uri = "https://orders.example/rules/"});
    check_xpath_round_trip(
        state,
        &(xpath_round_trip_case){
            .expression_text =
                "let $acc := function($a, $b) { $a || '-' || $b } "
                "return fn:fold-left(('paid', 'packed', 'shipped'), 'new', $acc)",
            .xml_text = NULL,
            .static_base_uri = NULL});

    /* External variables survive save/load and are queryable via variable_count/get_variable. */
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *compiler_processor = make_processor(state, allocator);
    sxml_processor *loader_processor = make_processor(state, allocator);
    shift_processor_identifiers(state, loader_processor);
    sxml_name_identifier variable_a = {0};
    sxml_name_identifier variable_b = {0};
    SXML_TEST_EXPECT(
        state, sxml_name_pool_intern_name(
                   sxml_processor_get_name_pool(compiler_processor),
                   &(sxml_name_request){.namespace_uri = {.index = 0},
                                        .local_name = SXML_BYTE_VIEW_FROM_LITERAL("rate")},
                   &variable_a) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_name_pool_intern_name(
                   sxml_processor_get_name_pool(compiler_processor),
                   &(sxml_name_request){.namespace_uri = {.index = 0},
                                        .local_name = SXML_BYTE_VIEW_FROM_LITERAL("qty")},
                   &variable_b) == SXML_STATUS_OK);
    const sxml_variable_declaration declarations[2] = {
        {.variable_name = variable_a,
         .declared_type = {.item_type = {.index = SXML_TYPE_ITEM},
                           .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}},
        {.variable_name = variable_b,
         .declared_type = {.item_type = {.index = SXML_TYPE_ITEM},
                           .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}},
    };
    sxml_xpath_expression *original = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_create(
            allocator,
            &(sxml_xpath_expression_configuration){
                .processor = compiler_processor,
                .expression_text = SXML_BYTE_VIEW_FROM_LITERAL("$rate * $qty"),
                .static_context = {.variable_declarations = {.variable_declarations = declarations,
                                                             .variable_declaration_count = 2U}}},
            &original) == SXML_STATUS_OK);
    sxml_output_buffer *image_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(state,
                     sxml_xpath_expression_save(original,
                                                sxml_output_buffer_as_output_stream(image_buffer)) ==
                         SXML_STATUS_OK);
    sxml_xpath_expression *loaded = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_load(
                   allocator,
                   &(sxml_program_load_request){
                       .processor = loader_processor,
                       .image_bytes = sxml_output_buffer_get_bytes(image_buffer)},
                   &loaded) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_xpath_expression_variable_count(loaded) == 2U);
    sxml_variable_declaration first_variable;
    sxml_variable_declaration second_variable;
    SXML_TEST_EXPECT(state, sxml_xpath_expression_get_variable(loaded, 0, &first_variable) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_xpath_expression_get_variable(loaded, 1, &second_variable) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_xpath_expression_get_variable(loaded, 2, &second_variable) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    sxml_name_parts first_parts;
    sxml_name_parts second_parts;
    SXML_TEST_EXPECT(
        state, sxml_name_pool_get_name_parts(sxml_processor_get_name_pool(loader_processor),
                                             first_variable.variable_name,
                                             &first_parts) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_name_pool_get_name_parts(sxml_processor_get_name_pool(loader_processor),
                                             second_variable.variable_name,
                                             &second_parts) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(first_parts.local_name,
                                                  SXML_BYTE_VIEW_FROM_LITERAL("rate")));
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(second_parts.local_name,
                                                  SXML_BYTE_VIEW_FROM_LITERAL("qty")));
    const sxml_program_view view = sxml_xpath_expression_program(loaded);
    SXML_TEST_EXPECT(state, view.language == SXML_PROGRAM_LANGUAGE_XPATH &&
                                view.internal_unit != NULL);
    sxml_xpath_expression_destroy(loaded);
    sxml_xpath_expression_destroy(original);
    sxml_output_buffer_destroy(image_buffer);
    sxml_processor_destroy(loader_processor);
    sxml_processor_destroy(compiler_processor);
}

/* ---------------------------------------------------- XQuery round-trip */

static void test_xquery_round_trip(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    static const char *const query_text =
        "declare namespace output = 'http://www.w3.org/2010/xslt-xquery-serialization';\n"
        "declare namespace ord = 'urn:orders';\n"
        "declare option output:method 'xml';\n"
        "declare option output:indent 'yes';\n"
        "declare option output:omit-xml-declaration 'yes';\n"
        "declare record ord:node(label as xs:string, next as ord:node?);\n"
        "declare %public function ord:collect($n as ord:node?) as xs:string* {\n"
        "  if (empty($n)) then () else ($n?label, ord:collect($n?next))\n"
        "};\n"
        "let $chain := ord:node('created', ord:node('paid', ord:node('shipped', ())))\n"
        "let $safe := try { 10 idiv 0 } catch err:FOAR0001 { 'caught-div0' }\n"
        "return <summary>{ for $o in /orders/order order by $o/@id descending return\n"
        "  typeswitch ($o) case element(order) return <entry id='{$o/@id}' state='{$safe}'>{string-join(ord:collect($chain), '>')}</entry> default return ()\n"
        "}</summary>";
    static const char *const order_xml =
        "<orders><order id='1001'/><order id='1002'/></orders>";

    sxml_processor *compiler_processor = make_processor(state, allocator);
    sxml_processor *loader_processor = make_processor(state, allocator);
    shift_processor_identifiers(state, loader_processor);

    sxml_xquery_query *original = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_create(
                   allocator,
                   &(sxml_xquery_query_configuration){
                       .processor = compiler_processor,
                       .expression_text = view_from_c_string(query_text),
                       .source_name = SXML_BYTE_VIEW_FROM_LITERAL("summary.xq"),
                       .error_record = &error_record},
                   &original) == SXML_STATUS_OK);

    sxml_output_buffer *image_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_save(original, sxml_output_buffer_as_output_stream(image_buffer)) ==
                   SXML_STATUS_OK);

    const sxml_byte_view image_bytes = sxml_output_buffer_get_bytes(image_buffer);
    sxml_program_header_info header_info;
    memset(&header_info, 0, sizeof(header_info));
    SXML_TEST_EXPECT(state, sxml_program_image_inspect(image_bytes, &header_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, header_info.language == SXML_PROGRAM_LANGUAGE_XQUERY);
    SXML_TEST_EXPECT(state, header_info.code_format == SXML_PROGRAM_CODE_FORMAT_BYTECODE);

    /* Loading an XQuery image as XPath must fail cleanly. */
    sxml_xpath_expression *wrong_xpath = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_load(
                   allocator,
                   &(sxml_program_load_request){.processor = loader_processor,
                                                .image_bytes = image_bytes},
                   &wrong_xpath) == SXML_STATUS_MALFORMED_INPUT);
    SXML_TEST_EXPECT(state, wrong_xpath == NULL);

    sxml_xquery_query *loaded = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_load(
                   allocator,
                   &(sxml_program_load_request){.processor = loader_processor,
                                                .image_bytes = image_bytes},
                   &loaded) == SXML_STATUS_OK);
    const sxml_ir_unit *loaded_unit = sxml_xquery_query_get_unit(loaded);
    SXML_TEST_EXPECT(state, loaded_unit != NULL && loaded_unit->bytecode != NULL &&
                                loaded_unit->expressions == NULL &&
                                loaded_unit->expression_count == 0U);

    /* Verify serialization parameters survived round-trip. */
    const sxml_serialization_parameters loaded_params =
        sxml_xquery_query_get_serialization_parameters(loaded);
    SXML_TEST_EXPECT(state, loaded_params.serialization_method == SXML_SERIALIZATION_METHOD_XML);
    SXML_TEST_EXPECT(state, loaded_params.indent == SXML_SERIALIZATION_FLAG_YES);
    SXML_TEST_EXPECT(state, loaded_params.omit_xml_declaration == SXML_SERIALIZATION_FLAG_YES);

    sxml_item compiler_root = parse_xml_document(state, compiler_processor, order_xml);
    sxml_item loader_root = parse_xml_document(state, loader_processor, order_xml);

    sxml_sequence original_result = sxml_sequence_empty();
    sxml_sequence loaded_result = sxml_sequence_empty();
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_evaluate(
                   original,
                   &(sxml_xquery_evaluation_request){
                       .dynamic_context = {.has_context_value = true,
                                           .context_value = sxml_sequence_from_item(compiler_root)}},
                   &original_result) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_evaluate(
                   loaded,
                   &(sxml_xquery_evaluation_request){
                       .dynamic_context = {.has_context_value = true,
                                           .context_value = sxml_sequence_from_item(loader_root)}},
                   &loaded_result) == SXML_STATUS_OK);

    sxml_output_buffer *expected_out = make_output_buffer(state, allocator);
    sxml_output_buffer *actual_out = make_output_buffer(state, allocator);
    const sxml_serialization_parameters original_params =
        sxml_xquery_query_get_serialization_parameters(original);
    SXML_TEST_EXPECT(
        state, sxml_serialize_sequence(
                   sxml_processor_get_item_heap(compiler_processor),
                   &(sxml_serialization_request){.value = original_result,
                                                 .serialization_parameters = original_params},
                   sxml_output_buffer_as_output_stream(expected_out)) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_serialize_sequence(
                   sxml_processor_get_item_heap(loader_processor),
                   &(sxml_serialization_request){.value = loaded_result,
                                                 .serialization_parameters = loaded_params},
                   sxml_output_buffer_as_output_stream(actual_out)) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(expected_out),
                                                  sxml_output_buffer_get_bytes(actual_out)));

    sxml_sequence_release(original_result);
    sxml_sequence_release(loaded_result);
    sxml_item_release(compiler_root);
    sxml_item_release(loader_root);
    sxml_output_buffer_destroy(expected_out);
    sxml_output_buffer_destroy(actual_out);
    sxml_output_buffer_destroy(image_buffer);
    sxml_xquery_query_destroy(original);
    sxml_xquery_query_destroy(loaded);
    sxml_processor_destroy(compiler_processor);
    sxml_processor_destroy(loader_processor);
}

/* --------------------------------------- Full Text optional feature gate */

static void test_full_text_feature_gating(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *ft_compiler = make_full_text_processor(state, allocator);
    sxml_processor *plain_loader = make_processor(state, allocator);
    sxml_processor *ft_loader = make_full_text_processor(state, allocator);

    static const char *const ft_query =
        "<ticket>Payment refund requested for duplicate invoice</ticket> contains text 'refund' ftand 'invoice'";

    sxml_xquery_query *original = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_create(
                   allocator,
                   &(sxml_xquery_query_configuration){
                       .processor = ft_compiler,
                       .expression_text = view_from_c_string(ft_query),
                       .source_name = SXML_BYTE_VIEW_FROM_LITERAL("ticket-search.xq")},
                   &original) == SXML_STATUS_OK);

    sxml_output_buffer *image_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_save(original, sxml_output_buffer_as_output_stream(image_buffer)) ==
                   SXML_STATUS_OK);

    const sxml_byte_view image_bytes = sxml_output_buffer_get_bytes(image_buffer);
    sxml_program_header_info header_info;
    memset(&header_info, 0, sizeof(header_info));
    SXML_TEST_EXPECT(state, sxml_program_image_inspect(image_bytes, &header_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, header_info.required_optional_features_mask != 0U);

    /* Loading into a processor without Full Text must fail with UNSUPPORTED_FEATURE. */
    sxml_xquery_query *rejected = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_load(
                   allocator,
                   &(sxml_program_load_request){.processor = plain_loader,
                                                .image_bytes = image_bytes},
                   &rejected) == SXML_STATUS_UNSUPPORTED_FEATURE);
    SXML_TEST_EXPECT(state, rejected == NULL);

    /* Loading into a processor with Full Text succeeds and evaluates to true(). */
    sxml_xquery_query *loaded = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xquery_query_load(
                   allocator,
                   &(sxml_program_load_request){.processor = ft_loader, .image_bytes = image_bytes},
                   &loaded) == SXML_STATUS_OK);

    sxml_sequence result = sxml_sequence_empty();
    SXML_TEST_EXPECT(state, sxml_xquery_query_evaluate(
                                loaded, &(sxml_xquery_evaluation_request){0}, &result) ==
                                SXML_STATUS_OK);
    sxml_output_buffer *out = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(state, serialize_sequence_adaptive(ft_loader, result, out) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(out),
                                                  SXML_BYTE_VIEW_FROM_LITERAL("true()")));

    sxml_sequence_release(result);
    sxml_output_buffer_destroy(out);
    sxml_output_buffer_destroy(image_buffer);
    sxml_xquery_query_destroy(original);
    sxml_xquery_query_destroy(loaded);
    sxml_processor_destroy(ft_compiler);
    sxml_processor_destroy(plain_loader);
    sxml_processor_destroy(ft_loader);
}

/* ----------------------------------------------------- XSLT round-trip */

static void test_xslt_round_trip(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    static const char *const stylesheet_text =
        "<xsl:stylesheet version='4.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform' xmlns:xs='http://www.w3.org/2001/XMLSchema' xmlns:inv='urn:invoice' exclude-result-prefixes='xs inv'>\n"
        "  <xsl:strip-space elements='invoice line'/>\n"
        "  <xsl:output method='xml' omit-xml-declaration='yes' use-character-maps='arrow'/>\n"
        "  <xsl:character-map name='arrow'><xsl:output-character character='&#xE001;' string='-&gt;'/></xsl:character-map>\n"
        "  <xsl:param name='currency' static='yes' select=\"'EUR'\"/>\n"
        "  <xsl:function name='inv:format-total' visibility='public' as='xs:string'>\n"
        "    <xsl:param name='amount' as='xs:decimal'/>\n"
        "    <xsl:sequence select=\"concat($currency, ':', format-number($amount, '0.00'))\"/>\n"
        "  </xsl:function>\n"
        "  <xsl:template name='inv:report' visibility='public'>\n"
        "    <report currency='{$currency}'><xsl:text>&#xE001;</xsl:text>ready</report>\n"
        "  </xsl:template>\n"
        "  <xsl:template match='invoice'>\n"
        "    <xsl:result-document href='audit.xml' method='xml' omit-xml-declaration='yes'>\n"
        "      <audit count='{count(line)}'/>\n"
        "    </xsl:result-document>\n"
        "    <bill currency='{$currency}'><xsl:apply-templates select='line' mode='inv:lines'/></bill>\n"
        "  </xsl:template>\n"
        "  <xsl:template match='line[@taxable=\"yes\"]' mode='inv:lines' priority='2'>\n"
        "    <taxed sku='{@sku}'>{inv:format-total(xs:decimal(@amount))}</taxed>\n"
        "  </xsl:template>\n"
        "  <xsl:template match='line' mode='inv:lines' priority='1'>\n"
        "    <exempt sku='{@sku}'>{inv:format-total(xs:decimal(@amount))}</exempt>\n"
        "  </xsl:template>\n"
        "  <xsl:template match='line' mode='#default'>\n"
        "    <flat>{@sku}</flat>\n"
        "  </xsl:template>\n"
        "</xsl:stylesheet>";

    static const char *const invoice_xml =
        "<invoice>\n"
        "  <line sku='A1' amount='19.5' taxable='yes'/>\n"
        "  <line sku='B2' amount='4.0' taxable='no'/>\n"
        "</invoice>";

    sxml_processor *compiler_processor = make_processor(state, allocator);
    sxml_processor *loader_processor = make_processor(state, allocator);
    shift_processor_identifiers(state, loader_processor);

    sxml_xslt_stylesheet *original = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_EXPECT(
        state, sxml_xslt_stylesheet_create(
                   allocator,
                   &(sxml_xslt_stylesheet_configuration){
                       .processor = compiler_processor,
                       .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                       .principal_module_text = view_from_c_string(stylesheet_text),
                       .source_name = SXML_BYTE_VIEW_FROM_LITERAL("invoice.xsl"),
                       .error_record = &error_record},
                   &original) == SXML_STATUS_OK);

    sxml_output_buffer *image_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state, sxml_xslt_stylesheet_save(original,
                                         sxml_output_buffer_as_output_stream(image_buffer)) ==
                   SXML_STATUS_OK);

    const sxml_byte_view image_bytes = sxml_output_buffer_get_bytes(image_buffer);
    sxml_program_header_info header_info;
    memset(&header_info, 0, sizeof(header_info));
    SXML_TEST_EXPECT(state, sxml_program_image_inspect(image_bytes, &header_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, header_info.language == SXML_PROGRAM_LANGUAGE_XSLT);
    SXML_TEST_EXPECT(state, header_info.code_format == SXML_PROGRAM_CODE_FORMAT_BYTECODE);

    sxml_xslt_stylesheet *loaded = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xslt_stylesheet_load(
                   allocator,
                   &(sxml_program_load_request){.processor = loader_processor,
                                                .image_bytes = image_bytes},
                   &loaded) == SXML_STATUS_OK);
    sxml_xslt_stylesheet_snapshot loaded_snapshot = {0};
    sxml_xslt_stylesheet_get_snapshot(loaded, &loaded_snapshot);
    SXML_TEST_EXPECT(state, loaded_snapshot.unit != NULL &&
                                loaded_snapshot.unit->bytecode != NULL &&
                                loaded_snapshot.unit->expressions == NULL &&
                                loaded_snapshot.unit->expression_count == 0U);

    /* 1. Default match invocation + secondary result document. */
    sxml_item compiler_root = parse_xml_document(state, compiler_processor, invoice_xml);
    sxml_item loader_root = parse_xml_document(state, loader_processor, invoice_xml);

    sxml_output_buffer *orig_out = make_output_buffer(state, allocator);
    sxml_output_buffer *load_out = make_output_buffer(state, allocator);
    sxml_xslt_result_document_collector *orig_docs = NULL;
    sxml_xslt_result_document_collector *load_docs = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xslt_result_document_collector_create(
                   allocator,
                   &(sxml_xslt_result_document_collector_configuration){.allocator = allocator},
                   &orig_docs) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_xslt_result_document_collector_create(
                   allocator,
                   &(sxml_xslt_result_document_collector_configuration){.allocator = allocator},
                   &load_docs) == SXML_STATUS_OK);

    sxml_sequence orig_principal = sxml_sequence_empty();
    sxml_sequence load_principal = sxml_sequence_empty();
    SXML_TEST_EXPECT(
        state, sxml_xslt_stylesheet_transform(
                   original,
                   &(sxml_xslt_transformation_request){
                       .has_initial_match_selection = true,
                       .initial_match_selection = sxml_sequence_from_item(compiler_root),
                       .base_output_uri = SXML_BYTE_VIEW_FROM_LITERAL("https://billing.example/out/"),
                       .result_delivery = SXML_XSLT_RESULT_DELIVERY_SERIALIZED,
                       .output_stream = sxml_output_buffer_as_output_stream(orig_out),
                       .result_document_handler =
                           sxml_xslt_result_document_collector_as_handler(orig_docs)},
                   &orig_principal) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_xslt_stylesheet_transform(
                   loaded,
                   &(sxml_xslt_transformation_request){
                       .has_initial_match_selection = true,
                       .initial_match_selection = sxml_sequence_from_item(loader_root),
                       .base_output_uri = SXML_BYTE_VIEW_FROM_LITERAL("https://billing.example/out/"),
                       .result_delivery = SXML_XSLT_RESULT_DELIVERY_SERIALIZED,
                       .output_stream = sxml_output_buffer_as_output_stream(load_out),
                       .result_document_handler =
                           sxml_xslt_result_document_collector_as_handler(load_docs)},
                   &load_principal) == SXML_STATUS_OK);

    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(orig_out),
                                                  sxml_output_buffer_get_bytes(load_out)));
    SXML_TEST_EXPECT(
        state, sxml_xslt_result_document_collector_get_result_document_count(orig_docs) == 1U);
    SXML_TEST_EXPECT(
        state, sxml_xslt_result_document_collector_get_result_document_count(load_docs) == 1U);
    sxml_xslt_collected_result_document orig_secondary;
    sxml_xslt_collected_result_document load_secondary;
    SXML_TEST_EXPECT(state, sxml_xslt_result_document_collector_get_result_document(
                                orig_docs, 0, &orig_secondary) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_xslt_result_document_collector_get_result_document(
                                load_docs, 0, &load_secondary) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(orig_secondary.absolute_uri,
                                                  load_secondary.absolute_uri));
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(orig_secondary.serialized_bytes,
                                                  load_secondary.serialized_bytes));

    /* 2. Named template invocation + character map on loaded stylesheet. */
    sxml_namespace_uri_identifier inv_uri = {0};
    sxml_name_identifier report_name = {0};
    SXML_TEST_EXPECT(state, sxml_name_pool_intern_namespace_uri(
                                sxml_processor_get_name_pool(loader_processor),
                                SXML_BYTE_VIEW_FROM_LITERAL("urn:invoice"), &inv_uri) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_name_pool_intern_name(
                   sxml_processor_get_name_pool(loader_processor),
                   &(sxml_name_request){.namespace_uri = inv_uri,
                                        .local_name = SXML_BYTE_VIEW_FROM_LITERAL("report")},
                   &report_name) == SXML_STATUS_OK);
    sxml_output_buffer_clear(load_out);
    sxml_sequence template_result = sxml_sequence_empty();
    SXML_TEST_EXPECT(
        state, sxml_xslt_stylesheet_transform(
                   loaded,
                   &(sxml_xslt_transformation_request){
                       .invocation_kind = SXML_XSLT_INVOCATION_KIND_CALL_TEMPLATE,
                       .initial_template_name = report_name,
                       .result_delivery = SXML_XSLT_RESULT_DELIVERY_SERIALIZED,
                       .output_stream = sxml_output_buffer_as_output_stream(load_out)},
                   &template_result) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state,
                     sxml_byte_view_equals(
                         sxml_output_buffer_get_bytes(load_out),
                         SXML_BYTE_VIEW_FROM_LITERAL("<report currency=\"EUR\">->ready</report>")));

    /* 3. Initial function invocation on loaded stylesheet. */
    sxml_name_identifier fn_name = {0};
    SXML_TEST_EXPECT(
        state, sxml_name_pool_intern_name(
                   sxml_processor_get_name_pool(loader_processor),
                   &(sxml_name_request){.namespace_uri = inv_uri,
                                        .local_name = SXML_BYTE_VIEW_FROM_LITERAL("format-total")},
                   &fn_name) == SXML_STATUS_OK);
    sxml_item amount_item = {.representation = 0};
    SXML_TEST_EXPECT(
        state, sxml_atomic_item_make(
                   sxml_processor_get_item_heap(loader_processor),
                   &(sxml_atomic_item_request){
                       .type = {.index = SXML_TYPE_XS_DECIMAL},
                       .datum = {.datum_kind = SXML_DATUM_KIND_DECIMAL,
                                 .datum_details = {
                                     .decimal_text = SXML_BYTE_VIEW_FROM_LITERAL("42.5")}}},
                   &amount_item) == SXML_STATUS_OK);
    const sxml_sequence fn_arg = sxml_sequence_from_item(amount_item);
    sxml_sequence fn_result = sxml_sequence_empty();
    SXML_TEST_EXPECT(
        state, sxml_xslt_stylesheet_transform(
                   loaded,
                   &(sxml_xslt_transformation_request){
                       .invocation_kind = SXML_XSLT_INVOCATION_KIND_CALL_FUNCTION,
                       .initial_function_name = fn_name,
                       .function_arguments = {.sequences = &fn_arg, .sequence_count = 1U},
                       .result_delivery = SXML_XSLT_RESULT_DELIVERY_RAW},
                   &fn_result) == SXML_STATUS_OK);
    sxml_output_buffer *fn_out = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state, serialize_sequence_adaptive(loader_processor, fn_result, fn_out) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(fn_out),
                                                  SXML_BYTE_VIEW_FROM_LITERAL("\"EUR:42.50\"")));

    sxml_sequence_release(fn_arg);
    sxml_sequence_release(fn_result);
    sxml_sequence_release(template_result);
    sxml_sequence_release(orig_principal);
    sxml_sequence_release(load_principal);
    sxml_item_release(compiler_root);
    sxml_item_release(loader_root);
    sxml_xslt_result_document_collector_destroy(orig_docs);
    sxml_xslt_result_document_collector_destroy(load_docs);
    sxml_output_buffer_destroy(fn_out);
    sxml_output_buffer_destroy(orig_out);
    sxml_output_buffer_destroy(load_out);
    sxml_output_buffer_destroy(image_buffer);
    sxml_xslt_stylesheet_destroy(original);
    sxml_xslt_stylesheet_destroy(loaded);
    sxml_processor_destroy(compiler_processor);
    sxml_processor_destroy(loader_processor);
}

/* --------------------------------------- C source export & corrupt inputs */

static void test_c_source_and_corrupt_containers(sxml_test_state *state) {
    sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = make_processor(state, allocator);

    sxml_xpath_expression *expression = NULL;
    SXML_TEST_EXPECT(state, sxml_xpath_expression_create(
                                allocator,
                                &(sxml_xpath_expression_configuration){
                                    .processor = processor,
                                    .expression_text = SXML_BYTE_VIEW_FROM_LITERAL("1 + 2 * 3")},
                                &expression) == SXML_STATUS_OK);

    sxml_output_buffer *image_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_save(expression,
                                          sxml_output_buffer_as_output_stream(image_buffer)) ==
                   SXML_STATUS_OK);
    const sxml_byte_view valid_image = sxml_output_buffer_get_bytes(image_buffer);

    /* C byte-array export. */
    sxml_output_buffer *c_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state, sxml_program_image_write_c_source(
                   &(sxml_program_c_source_request){
                       .image_bytes = valid_image,
                       .symbol_name = SXML_BYTE_VIEW_FROM_LITERAL("order_rule_image")},
                   sxml_output_buffer_as_output_stream(c_buffer)) == SXML_STATUS_OK);
    const sxml_byte_view c_text = sxml_output_buffer_get_bytes(c_buffer);
    SXML_TEST_EXPECT(state, c_text.byte_count > 40U);
    SXML_TEST_EXPECT(state, memcmp(c_text.bytes, "/* Generated", 12U) == 0);

    /* Invalid C identifiers rejected. */
    SXML_TEST_EXPECT(
        state, sxml_program_image_write_c_source(
                   &(sxml_program_c_source_request){
                       .image_bytes = valid_image,
                       .symbol_name = SXML_BYTE_VIEW_FROM_LITERAL("123bad")},
                   sxml_output_buffer_as_output_stream(c_buffer)) == SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(
        state, sxml_program_image_write_c_source(
                   &(sxml_program_c_source_request){
                       .image_bytes = valid_image,
                       .symbol_name = SXML_BYTE_VIEW_FROM_LITERAL("a-b")},
                   sxml_output_buffer_as_output_stream(c_buffer)) == SXML_STATUS_INVALID_ARGUMENT);

    /* Truncation at every byte offset must be rejected safely without crashes or leaks. */
    for (size_t cut_length = 0; cut_length < valid_image.byte_count; cut_length += 1U) {
        sxml_xpath_expression *bad = NULL;
        const sxml_status status = sxml_xpath_expression_load(
            allocator,
            &(sxml_program_load_request){
                .processor = processor,
                .image_bytes = {.bytes = valid_image.bytes, .byte_count = cut_length}},
            &bad);
        SXML_TEST_EXPECT(state, status != SXML_STATUS_OK && bad == NULL);
    }

    /* Trailing garbage, flipped payload byte, and bad magic must all be rejected. */
    void *copy_memory = NULL;
    SXML_TEST_EXPECT(
        state, sxml_allocator_allocate(
                   allocator,
                   (sxml_allocation_request){.byte_count = valid_image.byte_count + 1U,
                                             .alignment = 1},
                   &copy_memory) == SXML_STATUS_OK);
    uint8_t *mutated = (uint8_t *)copy_memory;
    memcpy(mutated, valid_image.bytes, valid_image.byte_count);
    mutated[valid_image.byte_count] = 0xAA;

    sxml_xpath_expression *bad = NULL;
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_load(
                   allocator,
                   &(sxml_program_load_request){
                       .processor = processor,
                       .image_bytes = {.bytes = mutated, .byte_count = valid_image.byte_count + 1U}},
                   &bad) == SXML_STATUS_MALFORMED_INPUT);

    mutated[valid_image.byte_count - 1U] ^= 0x01U;
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_load(
                   allocator,
                   &(sxml_program_load_request){
                       .processor = processor,
                       .image_bytes = {.bytes = mutated, .byte_count = valid_image.byte_count}},
                   &bad) == SXML_STATUS_MALFORMED_INPUT);

    mutated[0] = 'X';
    SXML_TEST_EXPECT(
        state, !sxml_program_image_has_magic(
                   (sxml_byte_view){.bytes = mutated, .byte_count = valid_image.byte_count}));
    SXML_TEST_EXPECT(
        state, sxml_xpath_expression_load(
                   allocator,
                   &(sxml_program_load_request){
                       .processor = processor,
                       .image_bytes = {.bytes = mutated, .byte_count = valid_image.byte_count}},
                   &bad) == SXML_STATUS_MALFORMED_INPUT);

    sxml_allocator_release(allocator, mutated);
    sxml_output_buffer_destroy(c_buffer);
    sxml_output_buffer_destroy(image_buffer);
    sxml_xpath_expression_destroy(expression);
    sxml_processor_destroy(processor);
}

typedef struct schematron_finding_collector {
    size_t failed_assert_count;
    size_t successful_report_count;
    size_t fired_rule_count;
} schematron_finding_collector;

static sxml_status collect_schematron_report(void *state, const sxml_schematron_report *report) {
    schematron_finding_collector *collector = (schematron_finding_collector *)state;
    switch (report->report_kind) {
    case SXML_SCHEMATRON_REPORT_KIND_FAILED_ASSERT:
        collector->failed_assert_count += 1U;
        break;
    case SXML_SCHEMATRON_REPORT_KIND_SUCCESSFUL_REPORT:
        collector->successful_report_count += 1U;
        break;
    case SXML_SCHEMATRON_REPORT_KIND_FIRED_RULE:
        collector->fired_rule_count += 1U;
        break;
    }
    return SXML_STATUS_OK;
}

static const sxml_schematron_report_sink_operations collect_schematron_operations = {
    .receive = collect_schematron_report};

static void test_schematron_round_trip(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *compile_processor = make_processor(state, allocator);
    sxml_processor *load_processor = make_processor(state, allocator);
    shift_processor_identifiers(state, load_processor);

    static const char schema_text[] =
        "<sch:schema xmlns:sch='http://purl.oclc.org/dsdl/schematron'"
        "            queryBinding='xpath4' schemaVersion='1.0'>"
        "  <sch:title>Order Rules</sch:title>"
        "  <sch:ns prefix='ord' uri='urn:orders'/>"
        "  <sch:pattern id='amounts'>"
        "    <sch:rule context='ord:order'>"
        "      <sch:assert id='a1' role='error' test='xs:integer(@total) gt 0'>"
        "        Total must be positive"
        "      </sch:assert>"
        "      <sch:report id='r1' role='info' test='@priority = \"high\"'>"
        "        High priority order"
        "      </sch:report>"
        "    </sch:rule>"
        "  </sch:pattern>"
        "</sch:schema>";

    sxml_schematron *original = NULL;
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_create(
            allocator,
            &(sxml_schematron_configuration){
                .processor = compile_processor,
                .document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT,
                .document_text = sxml_byte_view_from_c_string(schema_text),
                .document_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:orders.sch"),
                .error_record = &error_record},
            &original) == SXML_STATUS_OK);

    sxml_output_buffer *image_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(state, sxml_schematron_save(original,
                                                 sxml_output_buffer_as_output_stream(image_buffer)) ==
                                SXML_STATUS_OK);
    const sxml_byte_view image = sxml_output_buffer_get_bytes(image_buffer);
    SXML_TEST_EXPECT(state, sxml_program_image_has_magic(image));

    sxml_program_header_info header_info;
    memset(&header_info, 0, sizeof(header_info));
    SXML_TEST_EXPECT(state, sxml_program_image_inspect(image, &header_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, header_info.language == SXML_PROGRAM_LANGUAGE_SCHEMATRON);
    SXML_TEST_EXPECT(state, header_info.code_format == SXML_PROGRAM_CODE_FORMAT_BYTECODE);

    sxml_schematron *loaded = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_load(
            allocator,
            &(sxml_program_load_request){.processor = load_processor, .image_bytes = image},
            &loaded) == SXML_STATUS_OK);

    sxml_schematron_description original_description;
    sxml_schematron_description loaded_description;
    sxml_schematron_describe(original, &original_description);
    sxml_schematron_describe(loaded, &loaded_description);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(original_description.title, loaded_description.title));
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(original_description.query_binding,
                                                  loaded_description.query_binding));
    SXML_TEST_EXPECT(state,
                     sxml_byte_view_equals(original_description.phase_id, loaded_description.phase_id));

    const sxml_program_view loaded_view = sxml_schematron_program(loaded);
    SXML_TEST_EXPECT(state, loaded_view.language == SXML_PROGRAM_LANGUAGE_SCHEMATRON);
    SXML_TEST_EXPECT(state, loaded_view.internal_unit != NULL);

    static const char document_text[] =
        "<ord:orders xmlns:ord='urn:orders'>"
        "  <ord:order total='10' priority='high'/>"
        "  <ord:order total='0' priority='low'/>"
        "</ord:orders>";
    const sxml_item document_node = parse_xml_document(state, load_processor, document_text);

    schematron_finding_collector collector = {0};
    sxml_output_buffer *svrl_buffer = make_output_buffer(state, allocator);
    sxml_schematron_outcome outcome;
    memset(&outcome, 0, sizeof(outcome));
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_validate_node(
            loaded,
            &(sxml_schematron_validation_request){
                .node = document_node,
                .reports_fired_rules = true,
                .report_sink = {.state = &collector, .operations = &collect_schematron_operations},
                .svrl_output_stream = sxml_output_buffer_as_output_stream(svrl_buffer),
                .error_record = &error_record},
            &outcome) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, outcome.finding_count == 2U);
    SXML_TEST_EXPECT(state, outcome.error_finding_count == 1U);
    SXML_TEST_EXPECT(state, collector.failed_assert_count == 1U);
    SXML_TEST_EXPECT(state, collector.successful_report_count == 1U);
    SXML_TEST_EXPECT(state, collector.fired_rule_count == 2U);
    SXML_TEST_EXPECT(state, sxml_output_buffer_get_bytes(svrl_buffer).byte_count > 0U);

    sxml_output_buffer_destroy(svrl_buffer);
    sxml_item_release(document_node);
    sxml_schematron_destroy(loaded);
    sxml_schematron_destroy(original);
    sxml_output_buffer_destroy(image_buffer);
    sxml_processor_destroy(load_processor);
    sxml_processor_destroy(compile_processor);
}

static bool byte_view_contains(sxml_byte_view haystack, sxml_byte_view needle) {
    if (needle.byte_count == 0) {
        return true;
    }
    if (needle.byte_count > haystack.byte_count) {
        return false;
    }
    for (size_t offset = 0; offset <= haystack.byte_count - needle.byte_count; offset += 1U) {
        if (memcmp(haystack.bytes + offset, needle.bytes, needle.byte_count) == 0) {
            return true;
        }
    }
    return false;
}

/* A compiled program and what its description should say. */
typedef struct described_program {
    sxml_program_view view;
    sxml_program_language expected_language;
    sxml_byte_view expected_language_name;
    bool expected_has_ir;
} described_program;

static void verify_disassembly_for_view(sxml_test_state *state, sxml_processor *processor,
                                        const described_program *program) {
    const sxml_program_view view = program->view;
    const sxml_program_language expected_lang = program->expected_language;
    const sxml_byte_view expected_lang_name = program->expected_language_name;
    const bool expected_has_ir = program->expected_has_ir;
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_program_description description;
    memset(&description, 0, sizeof(description));
    SXML_TEST_EXPECT(state, sxml_program_describe(view, &description) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, description.language == expected_lang);
    SXML_TEST_EXPECT(state, description.function_count >= 1U);
    SXML_TEST_EXPECT(state, description.instruction_count >= 1U);
    SXML_TEST_EXPECT(state, description.has_ir == expected_has_ir);

    /* Invalid indices return SXML_STATUS_INVALID_ARGUMENT. */
    sxml_program_function_description function_description;
    memset(&function_description, 0, sizeof(function_description));
    SXML_TEST_EXPECT(state, sxml_program_describe_function(view, 0, &function_description) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, sxml_program_describe_function(view, description.function_count + 1U,
                                                           &function_description) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, sxml_program_describe_function(view, 1U, &function_description) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, function_description.is_main);
    SXML_TEST_EXPECT(state, function_description.instruction_count >= 1U);
    SXML_TEST_EXPECT(state, function_description.entry_pc >= function_description.first_pc);

    sxml_program_instruction_description instruction_description;
    memset(&instruction_description, 0, sizeof(instruction_description));
    SXML_TEST_EXPECT(state, sxml_program_describe_instruction(view, 0, &instruction_description) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(
        state, sxml_program_describe_instruction(view, description.instruction_count + 1U,
                                                 &instruction_description) ==
                   SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state,
                     sxml_program_describe_instruction(view, function_description.entry_pc,
                                                       &instruction_description) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, instruction_description.mnemonic.byte_count > 0U);

    /* Single-instruction disassembly. */
    sxml_output_buffer *line_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(state, sxml_program_disassemble_instruction(
                                view, function_description.entry_pc,
                                sxml_output_buffer_as_output_stream(line_buffer)) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, byte_view_contains(sxml_output_buffer_get_bytes(line_buffer),
                                               instruction_description.mnemonic));
    sxml_output_buffer_destroy(line_buffer);

    /* TEXT disassembly. */
    sxml_output_buffer *text_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_program_disassemble(view, NULL, sxml_output_buffer_as_output_stream(text_buffer)) ==
            SXML_STATUS_OK);
    const sxml_byte_view text_bytes = sxml_output_buffer_get_bytes(text_buffer);
    SXML_TEST_EXPECT(state, byte_view_contains(text_bytes, SXML_BYTE_VIEW_FROM_LITERAL("function #1")));
    SXML_TEST_EXPECT(state, byte_view_contains(text_bytes, expected_lang_name));
    sxml_output_buffer_destroy(text_buffer);

    /* JSON disassembly: verify it parses cleanly with fn:parse-json(). */
    sxml_output_buffer *json_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_program_disassemble(
            view,
            &(sxml_program_disassembly_options){.format = SXML_PROGRAM_DISASSEMBLY_FORMAT_JSON},
            sxml_output_buffer_as_output_stream(json_buffer)) == SXML_STATUS_OK);
    const sxml_byte_view json_bytes = sxml_output_buffer_get_bytes(json_buffer);
    SXML_TEST_EXPECT(state, json_bytes.byte_count > 2U && json_bytes.bytes[0] == '{');

    sxml_item json_string_item = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_atomic_item_make(
            sxml_processor_get_item_heap(processor),
            &(sxml_atomic_item_request){
                .type = {.index = SXML_TYPE_XS_STRING},
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                          .datum_details = {.string = {.utf8 = json_bytes}}}},
            &json_string_item) == SXML_STATUS_OK);
    const sxml_sequence json_sequence = sxml_sequence_from_item(json_string_item);
    sxml_xpath_expression *json_check = NULL;
    sxml_error_record error_record = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_create(
            allocator,
            &(sxml_xpath_expression_configuration){
                .processor = processor,
                .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
                    "let $p := parse-json(.) return "
                    "($p?language || ':' || string($p?function_count) || ':' || "
                    "string(count($p?functions?*)))"),
                .error_record = &error_record},
            &json_check) == SXML_STATUS_OK);
    sxml_sequence check_result = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_evaluate(
            json_check,
            &(sxml_xpath_evaluation_request){
                .dynamic_context = {.has_context_value = true, .context_value = json_sequence},
                .error_record = &error_record},
            &check_result) == SXML_STATUS_OK);
    sxml_item check_item = {0};
    SXML_TEST_EXPECT(state, sxml_sequence_get_item(check_result, (sxml_item_request){0},
                                                   &check_item) == SXML_STATUS_OK);
    sxml_atomic_datum check_datum = {0};
    SXML_TEST_EXPECT(state, sxml_atomic_item_get_datum(check_item, &check_datum) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, byte_view_contains(check_datum.datum_details.string.utf8,
                                               expected_lang_name));
    sxml_sequence_release(check_result);
    sxml_xpath_expression_destroy(json_check);
    sxml_sequence_release(json_sequence);
    sxml_output_buffer_destroy(json_buffer);

    /* XML disassembly: verify it parses cleanly as well-formed XML and carries counts. */
    sxml_output_buffer *xml_buffer = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_program_disassemble(
            view,
            &(sxml_program_disassembly_options){.format = SXML_PROGRAM_DISASSEMBLY_FORMAT_XML},
            sxml_output_buffer_as_output_stream(xml_buffer)) == SXML_STATUS_OK);
    const sxml_byte_view xml_bytes = sxml_output_buffer_get_bytes(xml_buffer);
    sxml_item xml_document = {0};
    SXML_TEST_EXPECT(
        state, sxml_processor_parse_document(
                   processor, &(sxml_xml_parse_request){.input = xml_bytes}, &xml_document) ==
                   SXML_STATUS_OK);
    sxml_xpath_expression *xml_check = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_create(
            allocator,
            &(sxml_xpath_expression_configuration){
                .processor = processor,
                .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
                    "string(/sxml-program/@language) || ':' || string(count(//instruction))"),
                .error_record = &error_record},
            &xml_check) == SXML_STATUS_OK);
    sxml_sequence xml_result = {0};
    SXML_TEST_EXPECT(state,
                     sxml_xpath_expression_evaluate(
                         xml_check,
                         &(sxml_xpath_evaluation_request){
                             .dynamic_context = {.has_context_value = true,
                                                 .context_value =
                                                     sxml_sequence_from_item(xml_document)},
                             .error_record = &error_record},
                         &xml_result) == SXML_STATUS_OK);
    sxml_item xml_item = {0};
    SXML_TEST_EXPECT(state, sxml_sequence_get_item(xml_result, (sxml_item_request){0},
                                                   &xml_item) == SXML_STATUS_OK);
    sxml_atomic_datum xml_datum = {0};
    SXML_TEST_EXPECT(state, sxml_atomic_item_get_datum(xml_item, &xml_datum) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state,
                     byte_view_contains(xml_datum.datum_details.string.utf8, expected_lang_name));
    sxml_sequence_release(xml_result);
    sxml_xpath_expression_destroy(xml_check);
    sxml_item_release(xml_document);
    sxml_output_buffer_destroy(xml_buffer);
}

static void test_describe_and_disassemble(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = make_processor(state, allocator);
    sxml_error_record error_record = {0};

    /* 1. XPath with special JSON/XML escaping characters in string constants. */
    sxml_xpath_expression *expression = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_create(
            allocator,
            &(sxml_xpath_expression_configuration){
                .processor = processor,
                .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
                    "concat(\"<tag & 'q'>\\\", 'line1\n\tline2', string(40 + 2))"),
                .source_name = SXML_BYTE_VIEW_FROM_LITERAL("escape.xp"),
                .error_record = &error_record},
            &expression) == SXML_STATUS_OK);
    verify_disassembly_for_view(
        state, processor,
        &(described_program){.view = sxml_xpath_expression_program(expression),
                             .expected_language = SXML_PROGRAM_LANGUAGE_XPATH,
                             .expected_language_name = SXML_BYTE_VIEW_FROM_LITERAL("xpath"),
                             .expected_has_ir = true});

    /* Round-trip through .sxmlc: loaded program has has_ir == false and still disassembles. */
    sxml_output_buffer *xpath_image = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(state, sxml_xpath_expression_save(
                                expression, sxml_output_buffer_as_output_stream(xpath_image)) ==
                                SXML_STATUS_OK);
    sxml_xpath_expression *loaded_expression = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_load(
            allocator,
            &(sxml_program_load_request){
                .processor = processor,
                .image_bytes = sxml_output_buffer_get_bytes(xpath_image)},
            &loaded_expression) == SXML_STATUS_OK);
    verify_disassembly_for_view(
        state, processor,
        &(described_program){.view = sxml_xpath_expression_program(loaded_expression),
                             .expected_language = SXML_PROGRAM_LANGUAGE_XPATH,
                             .expected_language_name = SXML_BYTE_VIEW_FROM_LITERAL("xpath"),
                             .expected_has_ir = false});

    /* Test omit_constants + omit_source_locations + single-function filter. */
    sxml_output_buffer *filtered_json = make_output_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_program_disassemble(
            sxml_xpath_expression_program(expression),
            &(sxml_program_disassembly_options){
                .format = SXML_PROGRAM_DISASSEMBLY_FORMAT_JSON,
                .omit_constants = true,
                .omit_source_locations = true,
                .function_index = 1U},
            sxml_output_buffer_as_output_stream(filtered_json)) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state,
                     byte_view_contains(sxml_output_buffer_get_bytes(filtered_json),
                                        SXML_BYTE_VIEW_FROM_LITERAL("\"constants\":[]")));
    SXML_TEST_EXPECT(state,
                     !byte_view_contains(sxml_output_buffer_get_bytes(filtered_json),
                                         SXML_BYTE_VIEW_FROM_LITERAL("\"source\":")));
    sxml_output_buffer_destroy(filtered_json);
    sxml_xpath_expression_destroy(loaded_expression);
    sxml_output_buffer_destroy(xpath_image);
    sxml_xpath_expression_destroy(expression);

    /* 2. XQuery with user-defined function and external global variable. */
    sxml_xquery_query *query = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xquery_query_create(
            allocator,
            &(sxml_xquery_query_configuration){
                .processor = processor,
                .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
                    "declare variable $n external := 5;"
                    "declare function local:double($x as xs:integer) as xs:integer { $x * 2 };"
                    "<result>{local:double($n)}</result>"),
                .source_name = SXML_BYTE_VIEW_FROM_LITERAL("double.xq"),
                .error_record = &error_record},
            &query) == SXML_STATUS_OK);
    verify_disassembly_for_view(
        state, processor,
        &(described_program){.view = sxml_xquery_query_program(query),
                             .expected_language = SXML_PROGRAM_LANGUAGE_XQUERY,
                             .expected_language_name = SXML_BYTE_VIEW_FROM_LITERAL("xquery"),
                             .expected_has_ir = true});
    sxml_xquery_query_destroy(query);

    /* 3. XSLT stylesheet. */
    sxml_xslt_stylesheet *stylesheet = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xslt_stylesheet_create(
            allocator,
            &(sxml_xslt_stylesheet_configuration){
                .processor = processor,
                .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                .principal_module_text = SXML_BYTE_VIEW_FROM_LITERAL(
                    "<xsl:stylesheet version='3.0' "
                    "  xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>"
                    "  <xsl:template match='/'><ok/></xsl:template>"
                    "</xsl:stylesheet>"),
                .source_name = SXML_BYTE_VIEW_FROM_LITERAL("ok.xsl"),
                .error_record = &error_record},
            &stylesheet) == SXML_STATUS_OK);
    verify_disassembly_for_view(
        state, processor,
        &(described_program){.view = sxml_xslt_stylesheet_program(stylesheet),
                             .expected_language = SXML_PROGRAM_LANGUAGE_XSLT,
                             .expected_language_name = SXML_BYTE_VIEW_FROM_LITERAL("xslt"),
                             .expected_has_ir = true});
    sxml_xslt_stylesheet_destroy(stylesheet);

    /* 4. Schematron schema. */
    sxml_schematron *schematron = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_create(
            allocator,
            &(sxml_schematron_configuration){
                .processor = processor,
                .document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT,
                .document_text = SXML_BYTE_VIEW_FROM_LITERAL(
                    "<schema xmlns='http://purl.oclc.org/dsdl/schematron' queryBinding='xslt3'>"
                    "  <pattern><rule context='order'>"
                    "    <assert test='@total > 0'>positive</assert>"
                    "  </rule></pattern>"
                    "</schema>"),
                .document_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:check.sch"),
                .error_record = &error_record},
            &schematron) == SXML_STATUS_OK);
    verify_disassembly_for_view(
        state, processor,
        &(described_program){.view = sxml_schematron_program(schematron),
                             .expected_language = SXML_PROGRAM_LANGUAGE_SCHEMATRON,
                             .expected_language_name = SXML_BYTE_VIEW_FROM_LITERAL("schematron"),
                             .expected_has_ir = true});
    sxml_schematron_destroy(schematron);

    sxml_processor_destroy(processor);
}

int main(int argument_count, char **arguments) {
    static const sxml_test_case tests[] = {
        {.name = "xpath_round_trip", .function = test_xpath_round_trip},
        {.name = "xquery_round_trip", .function = test_xquery_round_trip},
        {.name = "full_text_feature_gating", .function = test_full_text_feature_gating},
        {.name = "xslt_round_trip", .function = test_xslt_round_trip},
        {.name = "schematron_round_trip", .function = test_schematron_round_trip},
        {.name = "describe_and_disassemble", .function = test_describe_and_disassemble},
        {.name = "c_source_and_corrupt_containers", .function = test_c_source_and_corrupt_containers},
    };
    return sxml_test_run_suite(
        &(sxml_test_suite){.name = "program", .cases = tests, .case_count = SXML_TEST_COUNT(tests)},
        (sxml_test_command_line){.argument_count = argument_count, .arguments = arguments});
}
