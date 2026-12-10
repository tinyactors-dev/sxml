#include "native_symbols_internal.h"

#include <stddef.h>

#include "xslt_accumulator_internal.h"
#include "xslt_evaluate_internal.h"
#include "xslt_group_internal.h"
#include "xslt_key_internal.h"
#include "xslt_lower_internal.h"
#include "xslt_output_internal.h"

/*
 * XSLT native symbol table (docs/BYTECODE.md, Task 3).
 *
 * Lives in its own translation unit so linking XSLT never pulls in XQuery-only
 * or optional feature code (D184, D227).
 */

static const sxml_native_function_view *const xslt_extra_views[] = {
    &sxml_xslt_key_functions,
    &sxml_xslt_accumulator_functions,
};

static const sxml_native_function *const xslt_internal_rows[] = {
    &sxml_xslt_cached_call_function,
    &sxml_xslt_merge_text_nodes_function,
    &sxml_xslt_evaluate_function,
    &sxml_xslt_for_each_group_function,
    &sxml_xslt_vacuous_function,
    &sxml_xslt_remove_deemed_empty_function,
    &sxml_xslt_error_code_function,
    &sxml_xslt_assertions_enabled_function,
    &sxml_xslt_message_function,
    &sxml_xslt_result_document_open_function,
    &sxml_xslt_result_document_close_function,
};

static const sxml_native_symbol_table xslt_table = {
    .language = SXML_LANGUAGE_XSLT,
    .get_library_parts = sxml_function_library_xslt_parts,
    .extra_views = {.native_function_views = xslt_extra_views,
                    .native_function_view_count =
                        sizeof(xslt_extra_views) / sizeof(xslt_extra_views[0])},
    .get_common_internals = sxml_native_common_internal_functions,
    .language_internals = {.native_functions = xslt_internal_rows,
                           .native_function_count =
                               sizeof(xslt_internal_rows) / sizeof(xslt_internal_rows[0])}};

const sxml_native_symbol_table *sxml_native_symbols_xslt(void) {
    return &xslt_table;
}
