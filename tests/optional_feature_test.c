/*
 * Tests for the optional features (include/sxml/processor.h, "Optional
 * features"; src/optional_feature_internal.h; D189): the configuration's
 * feature view, the processor's slots and feature states, the feature
 * data path through the resolver, and the test feature, with an
 * allocation-failure loop (D23). Every case checks for leaks.
 *
 * Golden file: tests/processor_test.c.
 */
#include "optional_feature_internal.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "test_runner.h"

#include <string.h>

#define TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

/* A counting allocator for one case; NULL when it cannot be made. */
static sxml_counting_allocator *make_counting_allocator(uint64_t failing_number) {
    sxml_counting_allocator *counting_allocator = NULL;
    if (sxml_counting_allocator_create(
            sxml_default_allocator(),
            &(sxml_counting_allocator_configuration){.backing_allocator = sxml_default_allocator(),
                                                     .failing_allocation_number = failing_number},
            &counting_allocator) != SXML_STATUS_OK) {
        return NULL;
    }
    return counting_allocator;
}

static uint64_t live_allocations(sxml_counting_allocator *counting_allocator) {
    return sxml_counting_allocator_read_counts(counting_allocator).live_allocation_count;
}

/* A processor's configuration with features and resolver. */
typedef struct feature_setup {
    sxml_allocator allocator;
    sxml_optional_feature_view optional_features;
    sxml_resource_resolver resource_resolver;
} feature_setup;

static sxml_processor_configuration feature_configuration(const feature_setup *setup) {
    return (sxml_processor_configuration){.allocator = setup->allocator,
                                          .resource_resolver = setup->resource_resolver,
                                          .optional_features = setup->optional_features};
}

/* -------------------------------------------------------------- Features */

static void test_test_feature_has_its_name(sxml_test_state *state) {
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(
                                sxml_optional_feature_get_name(sxml_test_optional_feature()),
                                TEXT("test")));
    SXML_TEST_EXPECT(state, sxml_optional_feature_get_name(
                                (sxml_optional_feature){.definition = NULL})
                                    .byte_count == 0);
}

static void test_all_features_lists_every_kind_once(sxml_test_state *state) {
    const sxml_optional_feature_view all = sxml_all_optional_features();
    /* Every kind but EXPath File, which a host names on purpose (D184,
       D200). */
    SXML_TEST_EXPECT(state,
                     all.optional_feature_count == (size_t)SXML_OPTIONAL_FEATURE_KIND_COUNT - 1);
    SXML_TEST_REQUIRE(state, sxml_optional_feature_view_is_valid(all));
    size_t expected_kind = 0;
    for (size_t feature_index = 0; feature_index < all.optional_feature_count;
         feature_index += 1) {
        const sxml_optional_feature_definition *definition =
            all.optional_features[feature_index].definition;
        if (expected_kind == (size_t)SXML_OPTIONAL_FEATURE_KIND_EXPATH_FILE) {
            expected_kind += 1;
        }
        /* In kind order, each kind once, each with operations and a name. */
        SXML_TEST_EXPECT(state, (size_t)definition->feature_kind == expected_kind);
        SXML_TEST_EXPECT(state, definition->operations != NULL);
        SXML_TEST_EXPECT(state, definition->feature_name.byte_count > 0);
        expected_kind += 1;
    }
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(
                                sxml_optional_feature_get_name(sxml_expath_file_feature()),
                                TEXT("expath-file")));
}

/* -------------------------------------------------------- Configuration */

static void test_processor_without_features_has_none(sxml_test_state *state) {
    sxml_counting_allocator *counting_allocator = make_counting_allocator(0);
    SXML_TEST_REQUIRE(state, counting_allocator != NULL);
    const feature_setup setup = {
        .allocator = sxml_counting_allocator_as_allocator(counting_allocator)};
    const sxml_processor_configuration configuration = feature_configuration(&setup);
    sxml_processor *processor = NULL;
    SXML_TEST_REQUIRE(state, sxml_processor_create(setup.allocator, &configuration, &processor) ==
                                 SXML_STATUS_OK);
    SXML_TEST_EXPECT(state,
                     !sxml_processor_has_optional_feature(processor, sxml_test_optional_feature()));
    /* The D162 place of a feature asks this and keeps its behaviour. */
    SXML_TEST_EXPECT(state, sxml_processor_find_optional_feature(
                                processor, SXML_OPTIONAL_FEATURE_KIND_TEST) == NULL);
    SXML_TEST_EXPECT(state, sxml_processor_find_optional_feature(
                                NULL, SXML_OPTIONAL_FEATURE_KIND_TEST) == NULL);
    int stand_in_state = 0;
    SXML_TEST_EXPECT(state, sxml_processor_set_optional_feature_state(
                                processor, SXML_OPTIONAL_FEATURE_KIND_TEST,
                                &stand_in_state) == SXML_STATUS_INVALID_ARGUMENT);
    sxml_processor_destroy(processor);
    SXML_TEST_EXPECT(state, live_allocations(counting_allocator) == 0);
    sxml_counting_allocator_destroy(counting_allocator);
}

static void test_configuration_names_features(sxml_test_state *state) {
    sxml_counting_allocator *counting_allocator = make_counting_allocator(0);
    SXML_TEST_REQUIRE(state, counting_allocator != NULL);
    /* Named twice: allowed. The array need not outlive initialize. */
    sxml_optional_feature features[2] = {sxml_test_optional_feature(),
                                         sxml_test_optional_feature()};
    const feature_setup setup = {
        .allocator = sxml_counting_allocator_as_allocator(counting_allocator),
        .optional_features = {.optional_features = features, .optional_feature_count = 2}};
    const sxml_processor_configuration configuration = feature_configuration(&setup);
    sxml_processor *processor = NULL;
    SXML_TEST_REQUIRE(state, sxml_processor_create(setup.allocator, &configuration, &processor) ==
                                 SXML_STATUS_OK);
    memset(features, 0, sizeof(features));
    SXML_TEST_EXPECT(state,
                     sxml_processor_has_optional_feature(processor, sxml_test_optional_feature()));
    SXML_TEST_EXPECT(state, !sxml_processor_has_optional_feature(
                                processor, (sxml_optional_feature){.definition = NULL}));
    SXML_TEST_EXPECT(state, sxml_processor_find_optional_feature(
                                processor, SXML_OPTIONAL_FEATURE_KIND_TEST) != NULL);
    SXML_TEST_EXPECT(state, sxml_processor_get_optional_feature_state(
                                processor, SXML_OPTIONAL_FEATURE_KIND_TEST) == NULL);
    sxml_processor_destroy(processor);
    SXML_TEST_EXPECT(state, live_allocations(counting_allocator) == 0);
    sxml_counting_allocator_destroy(counting_allocator);
}

static void test_configuration_rejects_malformed_views(sxml_test_state *state) {
    const sxml_optional_feature no_feature = {.definition = NULL};
    const sxml_optional_feature_view malformed_views[] = {
        {.optional_features = NULL, .optional_feature_count = 1},
        {.optional_features = &no_feature, .optional_feature_count = 1},
    };
    for (size_t view_index = 0; view_index < SXML_TEST_COUNT(malformed_views);
         view_index += 1) {
        const feature_setup setup = {.allocator = sxml_default_allocator(),
                                     .optional_features = malformed_views[view_index]};
        const sxml_processor_configuration configuration = feature_configuration(&setup);
        sxml_memory_requirements requirements = {.byte_count = 0, .alignment = 1};
        SXML_TEST_EXPECT(state, sxml_processor_memory_requirements(&configuration,
                                                                   &requirements) ==
                                    SXML_STATUS_INVALID_ARGUMENT);
        sxml_processor *processor = NULL;
        SXML_TEST_EXPECT(state, sxml_processor_create(setup.allocator, &configuration,
                                                      &processor) == SXML_STATUS_INVALID_ARGUMENT);
        SXML_TEST_EXPECT(state, processor == NULL);
    }
}

/* ---------------------------------------------------------- Feature data */

static const sxml_resource_entry test_feature_data_entries[] = {
    /* Initializers, not compound literals: a static initializer must be
       constant (C17, 6.7.9; GCC's -Wpedantic). */
    {.uri = SXML_BYTE_VIEW_INITIALIZER("urn:sxml:test-feature-data"),
     .content = SXML_BYTE_VIEW_INITIALIZER("twelve bytes")},
};

static const sxml_resource_entry_view test_feature_data = {
    .resource_entries = test_feature_data_entries, .resource_entry_count = 1};

/* One run of the test feature over a resolver. */
typedef struct feature_data_run {
    uint64_t failing_number;
    sxml_resource_resolver resolver;
    /* Whether the resolver has the feature's data. */
    bool has_data;
} feature_data_run;

/* Makes a processor with the test feature over run->resolver, asks the
   feature for its data twice, and checks the count it gives and that
   nothing leaked. Returns the first failure. */
static sxml_status read_test_feature_data(sxml_test_state *state, const feature_data_run *run) {
    sxml_counting_allocator *counting_allocator = make_counting_allocator(run->failing_number);
    if (counting_allocator == NULL) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    const sxml_optional_feature feature = sxml_test_optional_feature();
    const feature_setup setup = {
        .allocator = sxml_counting_allocator_as_allocator(counting_allocator),
        .optional_features = {.optional_features = &feature, .optional_feature_count = 1},
        .resource_resolver = run->resolver};
    const sxml_processor_configuration configuration = feature_configuration(&setup);
    sxml_processor *processor = NULL;
    sxml_status status = sxml_processor_create(setup.allocator, &configuration, &processor);
    for (int reading = 0; reading < 2 && status == SXML_STATUS_OK; reading += 1) {
        const sxml_test_feature_operations *operations = sxml_processor_find_optional_feature(
            processor, SXML_OPTIONAL_FEATURE_KIND_TEST);
        size_t byte_count = 99;
        status = operations->read_data_byte_count(processor, &byte_count);
        if (status == SXML_STATUS_OK) {
            SXML_TEST_EXPECT(state, byte_count == (run->has_data ? 12U : 0U));
            /* Kept after the first reading when there was data. */
            SXML_TEST_EXPECT(state, (sxml_processor_get_optional_feature_state(
                                         processor, SXML_OPTIONAL_FEATURE_KIND_TEST) != NULL) ==
                                        run->has_data);
        }
    }
    if (status == SXML_STATUS_OK && run->has_data) {
        /* A feature's state is set once. */
        int other_state = 0;
        SXML_TEST_EXPECT(state, sxml_processor_set_optional_feature_state(
                                    processor, SXML_OPTIONAL_FEATURE_KIND_TEST, &other_state) ==
                                    SXML_STATUS_INVALID_ARGUMENT);
    }
    sxml_processor_destroy(processor);
    SXML_TEST_EXPECT(state, live_allocations(counting_allocator) == 0);
    sxml_counting_allocator_destroy(counting_allocator);
    return status;
}

static void test_feature_reads_its_data_through_the_resolver(sxml_test_state *state) {
    SXML_TEST_EXPECT(state, read_test_feature_data(
                                state, &(feature_data_run){
                                           .failing_number = 0,
                                           .resolver = sxml_table_resource_resolver(
                                               &test_feature_data),
                                           .has_data = true}) == SXML_STATUS_OK);
}

static void test_feature_without_data_reads_none(sxml_test_state *state) {
    const sxml_resource_entry_view no_entries = {.resource_entries = NULL,
                                                 .resource_entry_count = 0};
    SXML_TEST_EXPECT(state, read_test_feature_data(
                                state, &(feature_data_run){
                                           .failing_number = 0,
                                           .resolver = sxml_table_resource_resolver(&no_entries),
                                           .has_data = false}) == SXML_STATUS_OK);
    /* The null resolver has nothing either. */
    SXML_TEST_EXPECT(state, read_test_feature_data(
                                state, &(feature_data_run){
                                           .failing_number = 0,
                                           .resolver = {.state = NULL, .operations = NULL},
                                           .has_data = false}) == SXML_STATUS_OK);
}

static void test_feature_data_survives_every_allocation_failure(sxml_test_state *state) {
    sxml_status status = SXML_STATUS_OUT_OF_MEMORY;
    uint64_t failing_number = 1;
    for (; failing_number < 1000 && status != SXML_STATUS_OK; failing_number += 1) {
        status = read_test_feature_data(
            state, &(feature_data_run){
                       .failing_number = failing_number,
                       .resolver = sxml_table_resource_resolver(&test_feature_data),
                       .has_data = true});
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OK || status == SXML_STATUS_OUT_OF_MEMORY);
    }
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
}

/* A reader that fails, to check that its failure is returned. */
static sxml_status failing_read(void *state, sxml_byte_view content) {
    (void)state;
    (void)content;
    return SXML_STATUS_MALFORMED_INPUT;
}

static const sxml_feature_data_reader_operations failing_reader_operations = {
    .read = failing_read,
};

static void test_read_data_returns_the_readers_failure(sxml_test_state *state) {
    sxml_counting_allocator *counting_allocator = make_counting_allocator(0);
    SXML_TEST_REQUIRE(state, counting_allocator != NULL);
    const feature_setup setup = {
        .allocator = sxml_counting_allocator_as_allocator(counting_allocator),
        .resource_resolver = sxml_table_resource_resolver(&test_feature_data)};
    const sxml_processor_configuration configuration = feature_configuration(&setup);
    sxml_processor *processor = NULL;
    SXML_TEST_REQUIRE(state, sxml_processor_create(setup.allocator, &configuration, &processor) ==
                                 SXML_STATUS_OK);
    sxml_feature_data_outcome outcome = {.is_available = true};
    SXML_TEST_EXPECT(state, sxml_optional_feature_read_data(
                                &(sxml_feature_data_request){
                                    .processor = processor,
                                    .resource_kind = SXML_RESOURCE_KIND_BINARY,
                                    .uri = TEXT("urn:sxml:test-feature-data"),
                                    .reader = {.state = NULL,
                                               .operations = &failing_reader_operations}},
                                &outcome) == SXML_STATUS_MALFORMED_INPUT);
    SXML_TEST_EXPECT(state, !outcome.is_available);
    /* No reader: an invalid request. */
    SXML_TEST_EXPECT(state, sxml_optional_feature_read_data(
                                &(sxml_feature_data_request){
                                    .processor = processor,
                                    .resource_kind = SXML_RESOURCE_KIND_BINARY,
                                    .uri = TEXT("urn:sxml:test-feature-data"),
                                    .reader = {.state = NULL, .operations = NULL}},
                                &outcome) == SXML_STATUS_INVALID_ARGUMENT);
    sxml_processor_destroy(processor);
    SXML_TEST_EXPECT(state, live_allocations(counting_allocator) == 0);
    sxml_counting_allocator_destroy(counting_allocator);
}

static void test_feature_namespace_bindings(sxml_test_state *state) {
    const sxml_optional_feature_namespace_binding_view null_view =
        sxml_optional_feature_get_namespace_bindings((sxml_optional_feature){.definition = NULL});
    SXML_TEST_EXPECT(state, null_view.binding_count == 0);
    SXML_TEST_EXPECT(state, null_view.bindings == NULL);

    const sxml_optional_feature_namespace_binding_view html_view =
        sxml_optional_feature_get_namespace_bindings(sxml_html_parser_feature());
    SXML_TEST_EXPECT(state, html_view.binding_count == 0);

    const struct {
        sxml_optional_feature feature;
        const char *prefix;
        const char *uri;
    } expected[] = {
        {sxml_expath_binary_feature(), "bin", "http://expath.org/ns/binary"},
        {sxml_expath_file_feature(), "file", "http://expath.org/ns/file"},
        {sxml_exi_feature(), "exi", "urn:sxml:exi"},
        {sxml_graph_feature(), "graph", "urn:sxml:graph"},
        {sxml_lex_feature(), "lex", "urn:sxml:lex"},
    };
    for (size_t index = 0; index < SXML_TEST_COUNT(expected); index += 1) {
        const sxml_optional_feature_namespace_binding_view view =
            sxml_optional_feature_get_namespace_bindings(expected[index].feature);
        SXML_TEST_REQUIRE(state, view.binding_count == 1);
        SXML_TEST_EXPECT(
            state, sxml_byte_view_equals(view.bindings[0].namespace_prefix,
                                         sxml_byte_view_from_c_string(expected[index].prefix)));
        SXML_TEST_EXPECT(
            state, sxml_byte_view_equals(view.bindings[0].namespace_uri,
                                         sxml_byte_view_from_c_string(expected[index].uri)));
    }

    const sxml_optional_feature_namespace_binding_view source_code_view =
        sxml_optional_feature_get_namespace_bindings(sxml_source_code_feature());
    SXML_TEST_REQUIRE(state, source_code_view.binding_count == 2);
    SXML_TEST_EXPECT(
        state, sxml_byte_view_equals(source_code_view.bindings[0].namespace_prefix, TEXT("sxml")));
    SXML_TEST_EXPECT(
        state, sxml_byte_view_equals(source_code_view.bindings[0].namespace_uri, TEXT("urn:sxml")));
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(source_code_view.bindings[1].namespace_prefix,
                                                  TEXT("tree-sitter")));
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(source_code_view.bindings[1].namespace_uri,
                                                  TEXT("urn:sxml:tree-sitter")));
}

/* ------------------------------------------------- Prefixes of features */

/* One compilation: an XPath expression or an XQuery main module, with
   the host's binding of prefix lex to other_uri when it is not empty. */
typedef struct prefix_run {
    sxml_processor *processor;
    const char *text;
    bool is_query;
    const char *other_uri;
} prefix_run;

/* What a run gave: its status, the error code's local name, and the
   result as text. */
typedef struct prefix_outcome {
    sxml_status status;
    char code[16];
    char text[64];
} prefix_outcome;

static void copy_text(sxml_byte_view text, char *target, size_t capacity) {
    const size_t byte_count = text.byte_count < capacity - 1 ? text.byte_count : capacity - 1;
    if (byte_count > 0) {
        memcpy(target, text.bytes, byte_count);
    }
    target[byte_count] = '\0';
}

/* Compiles and evaluates run's text, and serializes the result as text. */
static sxml_status run_prefix(sxml_allocator allocator, const prefix_run *run,
                              prefix_outcome *outcome) {
    *outcome = (prefix_outcome){.status = SXML_STATUS_OK};
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof error_record);
    sxml_namespace_binding binding = {.namespace_prefix = {.index = 0}, .namespace_uri = {.index = 0}};
    sxml_static_context_configuration static_context;
    memset(&static_context, 0, sizeof static_context);
    sxml_status status = SXML_STATUS_OK;
    if (run->other_uri != NULL) {
        sxml_name_pool *name_pool = sxml_processor_get_name_pool(run->processor);
        status = sxml_name_pool_intern_namespace_prefix(name_pool, TEXT("lex"),
                                                        &binding.namespace_prefix);
        if (status == SXML_STATUS_OK) {
            status = sxml_name_pool_intern_namespace_uri(
                name_pool, sxml_byte_view_from_c_string(run->other_uri), &binding.namespace_uri);
        }
        static_context.namespace_bindings = (sxml_namespace_binding_view){
            .namespace_bindings = &binding, .namespace_binding_count = 1};
    }
    sxml_xpath_expression *expression = NULL;
    sxml_xquery_query *query = NULL;
    if (status == SXML_STATUS_OK && run->is_query) {
        status = sxml_xquery_query_create(
            allocator,
            &(sxml_xquery_query_configuration){.processor = run->processor,
                                               .expression_text =
                                                   sxml_byte_view_from_c_string(run->text),
                                               .static_context = static_context,
                                               .error_record = &error_record},
            &query);
    } else if (status == SXML_STATUS_OK) {
        status = sxml_xpath_expression_create(
            allocator,
            &(sxml_xpath_expression_configuration){.processor = run->processor,
                                                   .expression_text =
                                                       sxml_byte_view_from_c_string(run->text),
                                                   .static_context = static_context,
                                                   .error_record = &error_record},
            &expression);
    }
    sxml_sequence result = sxml_sequence_empty();
    if (status == SXML_STATUS_OK && run->is_query) {
        status = sxml_xquery_query_evaluate(
            query, &(sxml_xquery_evaluation_request){.error_record = &error_record}, &result);
    } else if (status == SXML_STATUS_OK) {
        status = sxml_xpath_expression_evaluate(
            expression, &(sxml_xpath_evaluation_request){.error_record = &error_record}, &result);
    }
    sxml_output_buffer *buffer = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_output_buffer_create(
            allocator, &(sxml_output_buffer_configuration){.allocator = allocator}, &buffer);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_serialize_sequence(
            sxml_processor_get_item_heap(run->processor),
            &(sxml_serialization_request){
                .value = result,
                .serialization_parameters = {.serialization_method =
                                                 SXML_SERIALIZATION_METHOD_TEXT}},
            sxml_output_buffer_as_output_stream(buffer));
    }
    if (status == SXML_STATUS_OK) {
        copy_text(sxml_output_buffer_get_bytes(buffer), outcome->text, sizeof outcome->text);
    }
    copy_text(error_record.code.local_name, outcome->code, sizeof outcome->code);
    outcome->status = status;
    sxml_output_buffer_destroy(buffer);
    sxml_sequence_release(result);
    sxml_xpath_expression_destroy(expression);
    sxml_xquery_query_destroy(query);
    sxml_item_heap_clear_raised_error(sxml_processor_get_item_heap(run->processor));
    return status;
}

/* A processor with optional_features, from allocator. */
static sxml_status make_prefix_processor(sxml_allocator allocator,
                                         sxml_optional_feature_view optional_features,
                                         sxml_processor **processor) {
    return sxml_processor_create(
        allocator,
        &(sxml_processor_configuration){.allocator = allocator,
                                        .optional_features = optional_features},
        processor);
}

/* What a prefix run should give: the error code's local name and the
   result as text. */
typedef struct expected_prefix {
    const char *code;
    const char *text;
} expected_prefix;

static void expect_prefix(sxml_test_state *state, const prefix_run *run,
                          expected_prefix expected) {
    prefix_outcome outcome;
    sxml_counting_allocator *counting_allocator = make_counting_allocator(0);
    SXML_TEST_REQUIRE(state, counting_allocator != NULL);
    run_prefix(sxml_counting_allocator_as_allocator(counting_allocator), run, &outcome);
    SXML_TEST_EXPECT(state, strcmp(outcome.code, expected.code) == 0);
    SXML_TEST_EXPECT(state, strcmp(outcome.text, expected.text) == 0);
    SXML_TEST_EXPECT(state, live_allocations(counting_allocator) == 0);
    sxml_counting_allocator_destroy(counting_allocator);
}

static void test_processor_binds_its_features_prefixes(sxml_test_state *state) {
    sxml_counting_allocator *counting_allocator = make_counting_allocator(0);
    SXML_TEST_REQUIRE(state, counting_allocator != NULL);
    const sxml_allocator allocator = sxml_counting_allocator_as_allocator(counting_allocator);
    sxml_processor *with_lex = NULL;
    sxml_processor *without = NULL;
    const sxml_optional_feature lex = sxml_lex_feature();
    SXML_TEST_REQUIRE(state, make_prefix_processor(
                                 allocator,
                                 (sxml_optional_feature_view){.optional_features = &lex,
                                                              .optional_feature_count = 1U},
                                 &with_lex) == SXML_STATUS_OK);
    SXML_TEST_REQUIRE(state, make_prefix_processor(
                                 allocator,
                                 (sxml_optional_feature_view){.optional_features = &lex,
                                                              .optional_feature_count = 0U},
                                 &without) == SXML_STATUS_OK);
    static const char uri_of_lex[] = "namespace-uri-from-QName(xs:QName('lex:x'))";

    /* The feature's prefix is bound for an expression and a main module. */
    expect_prefix(state, &(prefix_run){.processor = with_lex, .text = uri_of_lex},
                  (expected_prefix){.code = "", .text = "urn:sxml:lex"});
    expect_prefix(state, &(prefix_run){.processor = with_lex, .text = uri_of_lex, .is_query = true},
                  (expected_prefix){.code = "", .text = "urn:sxml:lex"});
    /* Bound, so an unknown function in it is XPST0017, not XPST0081. */
    expect_prefix(state, &(prefix_run){.processor = with_lex, .text = "lex:absent()"},
                  (expected_prefix){.code = "XPST0017", .text = ""});
    /* The host's binding and a prolog declaration rebind it. */
    expect_prefix(state,
                  &(prefix_run){.processor = with_lex, .text = uri_of_lex, .other_uri = "urn:order"},
                  (expected_prefix){.code = "", .text = "urn:order"});
    expect_prefix(state,
                  &(prefix_run){.processor = with_lex,
                                .text = "declare namespace lex = 'urn:invoice'; "
                                        "namespace-uri-from-QName(xs:QName('lex:x'))",
                                .is_query = true},
                  (expected_prefix){.code = "", .text = "urn:invoice"});
    /* A processor without the feature binds nothing. */
    expect_prefix(state, &(prefix_run){.processor = without, .text = "lex:absent()"},
                  (expected_prefix){.code = "XPST0081", .text = ""});

    sxml_processor_destroy(with_lex);
    sxml_processor_destroy(without);
    SXML_TEST_EXPECT(state, live_allocations(counting_allocator) == 0);
    sxml_counting_allocator_destroy(counting_allocator);
}

/* Each allocation of compiling with a feature's prefix fails in turn:
   OUT_OF_MEMORY, no leak, until the run succeeds. */
static void test_feature_prefixes_survive_every_allocation_failure(sxml_test_state *state) {
    for (uint64_t failing_number = 1; failing_number < 100000; failing_number += 1) {
        sxml_counting_allocator *counting_allocator = make_counting_allocator(failing_number);
        SXML_TEST_REQUIRE(state, counting_allocator != NULL);
        const sxml_allocator allocator = sxml_counting_allocator_as_allocator(counting_allocator);
        sxml_processor *processor = NULL;
        const sxml_optional_feature lex = sxml_lex_feature();
        sxml_status status = make_prefix_processor(
            allocator,
            (sxml_optional_feature_view){.optional_features = &lex, .optional_feature_count = 1U},
            &processor);
        prefix_outcome outcome = {.status = status};
        for (int is_query = 0; status == SXML_STATUS_OK && is_query < 2; is_query += 1) {
            status = run_prefix(allocator,
                                &(prefix_run){.processor = processor,
                                              .text = "namespace-uri-from-QName(xs:QName('lex:x'))",
                                              .is_query = is_query == 1},
                                &outcome);
            SXML_TEST_EXPECT(state, status != SXML_STATUS_OK ||
                                        strcmp(outcome.text, "urn:sxml:lex") == 0);
        }
        sxml_processor_destroy(processor);
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OK || status == SXML_STATUS_OUT_OF_MEMORY);
        SXML_TEST_EXPECT(state, live_allocations(counting_allocator) == 0);
        sxml_counting_allocator_destroy(counting_allocator);
        if (status != SXML_STATUS_OUT_OF_MEMORY) {
            return;
        }
    }
    SXML_TEST_EXPECT(state, false);
}

static const sxml_test_case optional_feature_test_cases[] = {
    {.name = "test_feature_has_its_name", .function = test_test_feature_has_its_name},
    {.name = "all_features_lists_every_kind_once",
     .function = test_all_features_lists_every_kind_once},
    {.name = "processor_without_features_has_none",
     .function = test_processor_without_features_has_none},
    {.name = "configuration_names_features", .function = test_configuration_names_features},
    {.name = "configuration_rejects_malformed_views",
     .function = test_configuration_rejects_malformed_views},
    {.name = "feature_reads_its_data_through_the_resolver",
     .function = test_feature_reads_its_data_through_the_resolver},
    {.name = "feature_without_data_reads_none", .function = test_feature_without_data_reads_none},
    {.name = "feature_data_survives_every_allocation_failure",
     .function = test_feature_data_survives_every_allocation_failure},
    {.name = "read_data_returns_the_readers_failure",
     .function = test_read_data_returns_the_readers_failure},
    {.name = "feature_namespace_bindings", .function = test_feature_namespace_bindings},
    {.name = "processor_binds_its_features_prefixes",
     .function = test_processor_binds_its_features_prefixes},
    {.name = "feature_prefixes_survive_every_allocation_failure",
     .function = test_feature_prefixes_survive_every_allocation_failure},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){
            .name = "optional_feature",
            .cases = optional_feature_test_cases,
            .case_count = SXML_TEST_COUNT(optional_feature_test_cases),
        },
        (sxml_test_command_line){
            .argument_count = argument_count,
            .arguments = arguments,
        });
}
