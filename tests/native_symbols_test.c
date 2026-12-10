#include "native_symbols_internal.h"
#include "optional_feature_internal.h"
#include "processor_internal.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "test_runner.h"

#include <stddef.h>
#include <stdint.h>

typedef struct round_trip_case {
    const sxml_native_symbol_context *context;
    const sxml_native_function *expected;
    uint32_t expected_feature_bit;
} round_trip_case;

static void verify_round_trip(sxml_test_state *state, round_trip_case test_case) {
    sxml_native_symbol_encoding encoding = {0};
    const sxml_status encode_status =
        sxml_native_symbol_encode(test_case.context, test_case.expected, &encoding);
    SXML_TEST_EXPECT(state, encode_status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, encoding.optional_feature_bit == test_case.expected_feature_bit);
    const sxml_native_function *decoded = NULL;
    const sxml_status decode_status =
        sxml_native_symbol_decode(test_case.context, encoding.symbol, &decoded);
    SXML_TEST_EXPECT(state, decode_status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, decoded == test_case.expected);
}

static void verify_language_table(sxml_test_state *state, const sxml_native_symbol_table *table) {
    const sxml_native_symbol_context context = {.table = table, .processor = NULL};
    const sxml_native_function_view_list *parts = table->get_library_parts();
    SXML_TEST_EXPECT(state, parts != NULL && parts->native_function_view_count > 0);
    for (size_t part_index = 0; part_index < parts->native_function_view_count; part_index += 1) {
        const sxml_native_function_view *part = parts->native_function_views[part_index];
        for (size_t row_index = 0; row_index < part->native_function_count; row_index += 1) {
            verify_round_trip(state, (round_trip_case){.context = &context,
                                                       .expected = &part->native_functions[row_index],
                                                       .expected_feature_bit = 0});
        }
    }
    for (size_t view_index = 0; view_index < table->extra_views.native_function_view_count;
         view_index += 1) {
        const sxml_native_function_view *view =
            table->extra_views.native_function_views[view_index];
        for (size_t row_index = 0; row_index < view->native_function_count; row_index += 1) {
            verify_round_trip(state, (round_trip_case){.context = &context,
                                                       .expected = &view->native_functions[row_index],
                                                       .expected_feature_bit = 0});
        }
    }
    const sxml_native_function_pointer_view common = table->get_common_internals();
    for (size_t row_index = 0; row_index < common.native_function_count; row_index += 1) {
        verify_round_trip(state, (round_trip_case){.context = &context,
                                                   .expected = common.native_functions[row_index],
                                                   .expected_feature_bit = 0});
    }
    for (size_t row_index = 0; row_index < table->language_internals.native_function_count;
         row_index += 1) {
        verify_round_trip(
            state, (round_trip_case){.context = &context,
                                     .expected = table->language_internals.native_functions[row_index],
                                     .expected_feature_bit = 0});
    }
}

static void test_every_language_row_round_trips(sxml_test_state *state) {
    verify_language_table(state, sxml_native_symbols_xpath());
    verify_language_table(state, sxml_native_symbols_xquery());
    verify_language_table(state, sxml_native_symbols_xslt());
}

static void test_optional_features_enforce_availability(sxml_test_state *state) {
    sxml_processor *full_processor = NULL;
    sxml_processor *bare_processor = NULL;
    const sxml_optional_feature_view all_features = sxml_all_optional_features();
    SXML_TEST_EXPECT(
        state,
        sxml_processor_create(
            sxml_default_allocator(),
            &(sxml_processor_configuration){.allocator = sxml_default_allocator(),
                                            .optional_features = all_features},
            &full_processor) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        sxml_processor_create(
            sxml_default_allocator(),
            &(sxml_processor_configuration){.allocator = sxml_default_allocator()},
            &bare_processor) == SXML_STATUS_OK);
    if (full_processor == NULL || bare_processor == NULL) {
        sxml_processor_destroy(full_processor);
        sxml_processor_destroy(bare_processor);
        return;
    }

    const sxml_native_symbol_context full_context = {.table = sxml_native_symbols_xpath(),
                                                     .processor = full_processor};
    const sxml_native_symbol_context bare_context = {.table = sxml_native_symbols_xpath(),
                                                     .processor = bare_processor};

    size_t feature_rows_checked = 0;
    size_t internal_feature_rows_checked = 0;
    for (size_t feature_index = 0; feature_index < SXML_OPTIONAL_FEATURE_KIND_COUNT;
         feature_index += 1) {
        const sxml_optional_feature_definition *definition =
            full_processor->optional_features.slots[feature_index].definition;
        if (definition == NULL) {
            continue;
        }
        const uint32_t expected_bit = (uint32_t)1U << feature_index;
        if (definition->library_functions != NULL) {
            for (size_t row_index = 0;
                 row_index < definition->library_functions->native_function_count;
                 row_index += 1) {
                const sxml_native_function *row =
                    &definition->library_functions->native_functions[row_index];
                verify_round_trip(state,
                                  (round_trip_case){.context = &full_context,
                                                    .expected = row,
                                                    .expected_feature_bit = expected_bit});
                sxml_native_symbol_encoding encoded = {0};
                SXML_TEST_EXPECT(state,
                                 sxml_native_symbol_encode(&full_context, row, &encoded) ==
                                     SXML_STATUS_OK);
                /* Decoding on a processor without the feature must fail cleanly (D184). */
                const sxml_native_function *decoded = NULL;
                SXML_TEST_EXPECT(state,
                                 sxml_native_symbol_decode(&bare_context, encoded.symbol,
                                                           &decoded) ==
                                     SXML_STATUS_UNSUPPORTED_FEATURE);
                feature_rows_checked += 1;
            }
        }
        for (size_t row_index = 0;
             row_index < definition->internal_functions.native_function_count; row_index += 1) {
            const sxml_native_function *row =
                definition->internal_functions.native_functions[row_index];
            verify_round_trip(state,
                              (round_trip_case){.context = &full_context,
                                                .expected = row,
                                                .expected_feature_bit = expected_bit});
            sxml_native_symbol_encoding encoded = {0};
            SXML_TEST_EXPECT(state,
                             sxml_native_symbol_encode(&full_context, row, &encoded) ==
                                 SXML_STATUS_OK);
            const sxml_native_function *decoded = NULL;
            SXML_TEST_EXPECT(state,
                             sxml_native_symbol_decode(&bare_context, encoded.symbol, &decoded) ==
                                 SXML_STATUS_UNSUPPORTED_FEATURE);
            internal_feature_rows_checked += 1;
        }
    }
    SXML_TEST_EXPECT(state, feature_rows_checked > 0);
    SXML_TEST_EXPECT(state, internal_feature_rows_checked == 3U);

    sxml_processor_destroy(full_processor);
    sxml_processor_destroy(bare_processor);
}

static void test_corrupt_and_unknown_symbols_fail(sxml_test_state *state) {
    const sxml_native_symbol_context context = {.table = sxml_native_symbols_xpath(),
                                                .processor = NULL};
    const sxml_native_function unregistered = {.function_namespace = SXML_NAMESPACE_NONE,
                                               .properties = 0,
                                               .local_name = SXML_BYTE_VIEW_INITIALIZER("unknown"),
                                               .parameters = {NULL, 0},
                                               .result_type = SXML_BYTE_VIEW_INITIALIZER("item()*"),
                                               .call = NULL,
                                               .resumable_body = NULL};
    sxml_native_symbol_encoding encoding = {0};
    SXML_TEST_EXPECT(state,
                     sxml_native_symbol_encode(&context, &unregistered, &encoding) ==
                         SXML_STATUS_UNSUPPORTED_FEATURE);

    const sxml_native_function *decoded = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_native_symbol_decode(
                         &context,
                         (sxml_native_symbol){.domain = SXML_NATIVE_SYMBOL_DOMAIN_NONE,
                                              .group_index = 0,
                                              .row_index = 0},
                         &decoded) == SXML_STATUS_MALFORMED_INPUT);
    SXML_TEST_EXPECT(state,
                     sxml_native_symbol_decode(
                         &context,
                         (sxml_native_symbol){.domain = SXML_NATIVE_SYMBOL_DOMAIN_LIBRARY_PART,
                                              .group_index = 9999,
                                              .row_index = 0},
                         &decoded) == SXML_STATUS_MALFORMED_INPUT);
    SXML_TEST_EXPECT(state,
                     sxml_native_symbol_decode(
                         &context,
                         (sxml_native_symbol){.domain = SXML_NATIVE_SYMBOL_DOMAIN_COMMON_INTERNAL,
                                              .group_index = 1,
                                              .row_index = 0},
                         &decoded) == SXML_STATUS_MALFORMED_INPUT);
    SXML_TEST_EXPECT(state,
                     sxml_native_symbol_decode(
                         &context,
                         (sxml_native_symbol){.domain = SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE,
                                              .group_index = 999,
                                              .row_index = 0},
                         &decoded) == SXML_STATUS_MALFORMED_INPUT);
}

static void test_fingerprints_are_deterministic_and_distinct(sxml_test_state *state) {
    const uint64_t xpath_first = sxml_native_symbol_table_fingerprint(sxml_native_symbols_xpath());
    const uint64_t xpath_second = sxml_native_symbol_table_fingerprint(sxml_native_symbols_xpath());
    const uint64_t xquery_fingerprint =
        sxml_native_symbol_table_fingerprint(sxml_native_symbols_xquery());
    const uint64_t xslt_fingerprint =
        sxml_native_symbol_table_fingerprint(sxml_native_symbols_xslt());

    SXML_TEST_EXPECT(state, xpath_first != 0);
    SXML_TEST_EXPECT(state, xpath_first == xpath_second);
    SXML_TEST_EXPECT(state, xpath_first != xquery_fingerprint);
    SXML_TEST_EXPECT(state, xpath_first != xslt_fingerprint);
    SXML_TEST_EXPECT(state, xquery_fingerprint != xslt_fingerprint);
}

static const sxml_test_case native_symbols_test_cases[] = {
    {.name = "every_language_row_round_trips", .function = test_every_language_row_round_trips},
    {.name = "optional_features_enforce_availability",
     .function = test_optional_features_enforce_availability},
    {.name = "corrupt_and_unknown_symbols_fail",
     .function = test_corrupt_and_unknown_symbols_fail},
    {.name = "fingerprints_are_deterministic_and_distinct",
     .function = test_fingerprints_are_deterministic_and_distinct},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){.name = "native_symbols",
                           .cases = native_symbols_test_cases,
                           .case_count = SXML_TEST_COUNT(native_symbols_test_cases)},
        (sxml_test_command_line){.argument_count = argument_count, .arguments = arguments});
}
