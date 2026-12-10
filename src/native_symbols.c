#include "native_symbols_internal.h"

#include <stddef.h>
#include <stdint.h>

#include "evaluator_internal.h"
#include "function_library_internal.h"
#include "processor_internal.h"
#include "schema_scope_internal.h"
#include "xpath_compatibility_internal.h"
#include "xslt_number_internal.h"

/*
 * Common compiler-internal native rows and symbol codec (docs/BYTECODE.md,
 * Task 3).
 *
 * Every row listed in common_internal_rows lives in a translation unit
 * already linked by XPath, XQuery, and XSLT.
 */

static const sxml_native_function *const common_internal_rows[] = {
    &sxml_cursor_select_function,
    &sxml_but_with_function,
    &sxml_item_node_function,
    &sxml_schema_validate_function,
    &sxml_schema_validate_items_function,
    &sxml_evaluator_run_time_closure_function,
    &sxml_xpath_compatible_first_item_function,
    &sxml_xpath_compatible_string_function,
    &sxml_xpath_compatible_optional_string_function,
    &sxml_xpath_compatible_double_function,
    &sxml_xpath_compatible_optional_double_function,
    &sxml_xpath_compatible_operand_function,
    &sxml_xpath_compatible_comparison_function,
    &sxml_xslt_format_place_marker_function,
    &sxml_xslt_analyze_segments_function,
};

sxml_native_function_pointer_view sxml_native_common_internal_functions(void) {
    return (sxml_native_function_pointer_view){
        .native_functions = common_internal_rows,
        .native_function_count = sizeof(common_internal_rows) / sizeof(common_internal_rows[0])};
}

typedef struct sxml_row_match {
    bool is_found;
    uint16_t row_index;
} sxml_row_match;

/* Checks whether target points to an element of view->native_functions using
   uintptr_t arithmetic plus exact pointer equality to avoid UB on unrelated
   pointers. */
static sxml_row_match find_in_view(const sxml_native_function_view *view,
                                   const sxml_native_function *target) {
    if (view == NULL || view->native_functions == NULL || view->native_function_count == 0) {
        return (sxml_row_match){.is_found = false, .row_index = 0};
    }
    const uintptr_t target_address = (uintptr_t)target;
    const uintptr_t start_address = (uintptr_t)view->native_functions;
    const size_t stride = sizeof(sxml_native_function);
    const size_t total_bytes = view->native_function_count * stride;
    if (target_address >= start_address && target_address - start_address < total_bytes &&
        ((target_address - start_address) % stride) == 0) {
        const size_t candidate_index = (size_t)((target_address - start_address) / stride);
        if (candidate_index <= UINT16_MAX &&
            &view->native_functions[candidate_index] == target) {
            return (sxml_row_match){.is_found = true, .row_index = (uint16_t)candidate_index};
        }
    }
    return (sxml_row_match){.is_found = false, .row_index = 0};
}

static sxml_row_match find_in_pointer_view(sxml_native_function_pointer_view view,
                                           const sxml_native_function *target) {
    for (size_t row_index = 0; row_index < view.native_function_count; row_index += 1) {
        if (view.native_functions[row_index] == target && row_index <= UINT16_MAX) {
            return (sxml_row_match){.is_found = true, .row_index = (uint16_t)row_index};
        }
    }
    return (sxml_row_match){.is_found = false, .row_index = 0};
}

sxml_status sxml_native_symbol_encode(const sxml_native_symbol_context *context,
                                      const sxml_native_function *native_function,
                                      sxml_native_symbol_encoding *encoding) {
    if (context == NULL || context->table == NULL || native_function == NULL || encoding == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_native_symbol_table *table = context->table;
    const sxml_native_function_view_list *library_parts =
        table->get_library_parts != NULL ? table->get_library_parts() : NULL;
    if (library_parts != NULL) {
        for (size_t part_index = 0; part_index < library_parts->native_function_view_count;
             part_index += 1) {
            const sxml_row_match match =
                find_in_view(library_parts->native_function_views[part_index], native_function);
            if (match.is_found && part_index <= UINT16_MAX) {
                *encoding = (sxml_native_symbol_encoding){
                    .symbol = {.domain = SXML_NATIVE_SYMBOL_DOMAIN_LIBRARY_PART,
                               .group_index = (uint16_t)part_index,
                               .row_index = match.row_index},
                    .optional_feature_bit = 0};
                return SXML_STATUS_OK;
            }
        }
    }
    for (size_t view_index = 0; view_index < table->extra_views.native_function_view_count;
         view_index += 1) {
        const sxml_row_match match =
            find_in_view(table->extra_views.native_function_views[view_index], native_function);
        if (match.is_found && view_index <= UINT16_MAX) {
            *encoding = (sxml_native_symbol_encoding){
                .symbol = {.domain = SXML_NATIVE_SYMBOL_DOMAIN_EXTRA_VIEW,
                           .group_index = (uint16_t)view_index,
                           .row_index = match.row_index},
                .optional_feature_bit = 0};
            return SXML_STATUS_OK;
        }
    }
    if (table->get_common_internals != NULL) {
        const sxml_row_match match =
            find_in_pointer_view(table->get_common_internals(), native_function);
        if (match.is_found) {
            *encoding = (sxml_native_symbol_encoding){
                .symbol = {.domain = SXML_NATIVE_SYMBOL_DOMAIN_COMMON_INTERNAL,
                           .group_index = 0,
                           .row_index = match.row_index},
                .optional_feature_bit = 0};
            return SXML_STATUS_OK;
        }
    }
    {
        const sxml_row_match match =
            find_in_pointer_view(table->language_internals, native_function);
        if (match.is_found) {
            *encoding = (sxml_native_symbol_encoding){
                .symbol = {.domain = SXML_NATIVE_SYMBOL_DOMAIN_LANGUAGE_INTERNAL,
                           .group_index = 0,
                           .row_index = match.row_index},
                .optional_feature_bit = 0};
            return SXML_STATUS_OK;
        }
    }
    if (context->processor != NULL) {
        for (size_t feature_index = 0; feature_index < SXML_OPTIONAL_FEATURE_KIND_COUNT;
             feature_index += 1) {
            const sxml_optional_feature_definition *definition =
                context->processor->optional_features.slots[feature_index].definition;
            if (definition == NULL) {
                continue;
            }
            const sxml_row_match library_match =
                find_in_view(definition->library_functions, native_function);
            if (library_match.is_found) {
                *encoding = (sxml_native_symbol_encoding){
                    .symbol = {.domain = SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE,
                               .group_index = (uint16_t)feature_index,
                               .row_index = library_match.row_index},
                    .optional_feature_bit = (uint32_t)1U << feature_index};
                return SXML_STATUS_OK;
            }
            const sxml_row_match internal_match =
                find_in_pointer_view(definition->internal_functions, native_function);
            if (internal_match.is_found) {
                *encoding = (sxml_native_symbol_encoding){
                    .symbol = {.domain = SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE_INTERNAL,
                               .group_index = (uint16_t)feature_index,
                               .row_index = internal_match.row_index},
                    .optional_feature_bit = (uint32_t)1U << feature_index};
                return SXML_STATUS_OK;
            }
        }
    }
    return SXML_STATUS_UNSUPPORTED_FEATURE;
}

sxml_status sxml_native_symbol_decode(const sxml_native_symbol_context *context,
                                      sxml_native_symbol symbol,
                                      const sxml_native_function **native_function) {
    if (context == NULL || context->table == NULL || native_function == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_native_symbol_table *table = context->table;
    switch (symbol.domain) {
    case SXML_NATIVE_SYMBOL_DOMAIN_NONE:
        return SXML_STATUS_MALFORMED_INPUT;
    case SXML_NATIVE_SYMBOL_DOMAIN_LIBRARY_PART: {
        const sxml_native_function_view_list *library_parts =
            table->get_library_parts != NULL ? table->get_library_parts() : NULL;
        if (library_parts == NULL ||
            symbol.group_index >= library_parts->native_function_view_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        const sxml_native_function_view *part =
            library_parts->native_function_views[symbol.group_index];
        if (part == NULL || symbol.row_index >= part->native_function_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        *native_function = &part->native_functions[symbol.row_index];
        return SXML_STATUS_OK;
    }
    case SXML_NATIVE_SYMBOL_DOMAIN_EXTRA_VIEW: {
        if (symbol.group_index >= table->extra_views.native_function_view_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        const sxml_native_function_view *view =
            table->extra_views.native_function_views[symbol.group_index];
        if (view == NULL || symbol.row_index >= view->native_function_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        *native_function = &view->native_functions[symbol.row_index];
        return SXML_STATUS_OK;
    }
    case SXML_NATIVE_SYMBOL_DOMAIN_COMMON_INTERNAL: {
        const sxml_native_function_pointer_view common_internals =
            table->get_common_internals != NULL
                ? table->get_common_internals()
                : (sxml_native_function_pointer_view){.native_functions = NULL,
                                                      .native_function_count = 0};
        if (symbol.group_index != 0 || symbol.row_index >= common_internals.native_function_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        *native_function = common_internals.native_functions[symbol.row_index];
        return SXML_STATUS_OK;
    }
    case SXML_NATIVE_SYMBOL_DOMAIN_LANGUAGE_INTERNAL: {
        if (symbol.group_index != 0 ||
            symbol.row_index >= table->language_internals.native_function_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        *native_function = table->language_internals.native_functions[symbol.row_index];
        return SXML_STATUS_OK;
    }
    case SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE: {
        if (symbol.group_index >= SXML_OPTIONAL_FEATURE_KIND_COUNT) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        if (context->processor == NULL) {
            return SXML_STATUS_UNSUPPORTED_FEATURE;
        }
        const sxml_optional_feature_definition *definition =
            context->processor->optional_features.slots[symbol.group_index].definition;
        if (definition == NULL) {
            return SXML_STATUS_UNSUPPORTED_FEATURE;
        }
        if (definition->library_functions == NULL ||
            symbol.row_index >= definition->library_functions->native_function_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        *native_function = &definition->library_functions->native_functions[symbol.row_index];
        return SXML_STATUS_OK;
    }
    case SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE_INTERNAL: {
        if (symbol.group_index >= SXML_OPTIONAL_FEATURE_KIND_COUNT) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        if (context->processor == NULL) {
            return SXML_STATUS_UNSUPPORTED_FEATURE;
        }
        const sxml_optional_feature_definition *definition =
            context->processor->optional_features.slots[symbol.group_index].definition;
        if (definition == NULL) {
            return SXML_STATUS_UNSUPPORTED_FEATURE;
        }
        if (symbol.row_index >= definition->internal_functions.native_function_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        *native_function = definition->internal_functions.native_functions[symbol.row_index];
        return SXML_STATUS_OK;
    }
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

/* ----------------------------------------------------------- Fingerprints */

static const uint64_t sxml_fnv_offset_basis = UINT64_C(14695981039346656037);
static const uint64_t sxml_fnv_prime = UINT64_C(1099511628211);

static uint64_t hash_byte(uint64_t state, uint8_t value) {
    return (state ^ (uint64_t)value) * sxml_fnv_prime;
}

static uint64_t hash_uint32(uint64_t state, uint32_t value) {
    state = hash_byte(state, (uint8_t)(value & 0xffU));
    state = hash_byte(state, (uint8_t)((value >> 8U) & 0xffU));
    state = hash_byte(state, (uint8_t)((value >> 16U) & 0xffU));
    state = hash_byte(state, (uint8_t)((value >> 24U) & 0xffU));
    return state;
}

static uint64_t hash_bytes(uint64_t state, sxml_byte_view view) {
    state = hash_uint32(state, (uint32_t)view.byte_count);
    for (size_t byte_index = 0; byte_index < view.byte_count; byte_index += 1) {
        state = hash_byte(state, view.bytes[byte_index]);
    }
    return state;
}

static uint64_t hash_row(uint64_t state, const sxml_native_function *row) {
    state = hash_uint32(state, (uint32_t)row->function_namespace);
    state = hash_uint32(state, row->properties);
    state = hash_bytes(state, row->local_name);
    state = hash_uint32(state, (uint32_t)row->parameters.function_parameter_count);
    state = hash_bytes(state, row->result_type);
    return state;
}

static uint64_t hash_view(uint64_t state, const sxml_native_function_view *view) {
    if (view == NULL) {
        return hash_uint32(state, 0);
    }
    state = hash_uint32(state, (uint32_t)view->native_function_count);
    for (size_t row_index = 0; row_index < view->native_function_count; row_index += 1) {
        state = hash_row(state, &view->native_functions[row_index]);
    }
    return state;
}

static uint64_t hash_pointer_view(uint64_t state, sxml_native_function_pointer_view view) {
    state = hash_uint32(state, (uint32_t)view.native_function_count);
    for (size_t row_index = 0; row_index < view.native_function_count; row_index += 1) {
        state = hash_row(state, view.native_functions[row_index]);
    }
    return state;
}

uint64_t sxml_native_symbol_table_fingerprint(const sxml_native_symbol_table *table) {
    if (table == NULL) {
        return 0;
    }
    uint64_t state = sxml_fnv_offset_basis;
    state = hash_uint32(state, (uint32_t)table->language);
    const sxml_native_function_view_list *library_parts =
        table->get_library_parts != NULL ? table->get_library_parts() : NULL;
    if (library_parts != NULL) {
        state = hash_uint32(state, (uint32_t)library_parts->native_function_view_count);
        for (size_t part_index = 0; part_index < library_parts->native_function_view_count;
             part_index += 1) {
            state = hash_view(state, library_parts->native_function_views[part_index]);
        }
    } else {
        state = hash_uint32(state, 0);
    }
    state = hash_uint32(state, (uint32_t)table->extra_views.native_function_view_count);
    for (size_t view_index = 0; view_index < table->extra_views.native_function_view_count;
         view_index += 1) {
        state = hash_view(state, table->extra_views.native_function_views[view_index]);
    }
    const sxml_native_function_pointer_view common_internals =
        table->get_common_internals != NULL
            ? table->get_common_internals()
            : (sxml_native_function_pointer_view){.native_functions = NULL,
                                                  .native_function_count = 0};
    state = hash_pointer_view(state, common_internals);
    state = hash_pointer_view(state, table->language_internals);
    return state;
}

uint64_t sxml_native_symbol_features_fingerprint(const struct sxml_processor *processor,
                                                 uint32_t feature_mask) {
    uint64_t state = sxml_fnv_offset_basis;
    state = hash_uint32(state, feature_mask);
    if (processor == NULL || feature_mask == 0) {
        return state;
    }
    for (size_t feature_index = 0; feature_index < SXML_OPTIONAL_FEATURE_KIND_COUNT;
         feature_index += 1) {
        if ((feature_mask & ((uint32_t)1U << feature_index)) == 0) {
            continue;
        }
        const sxml_optional_feature_definition *definition =
            processor->optional_features.slots[feature_index].definition;
        state = hash_uint32(state, (uint32_t)feature_index);
        if (definition == NULL) {
            state = hash_uint32(state, 0);
            continue;
        }
        state = hash_bytes(state, definition->feature_name);
        state = hash_view(state, definition->library_functions);
        state = hash_pointer_view(state, definition->internal_functions);
    }
    return state;
}
