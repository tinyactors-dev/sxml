#include "native_symbols_internal.h"

#include <stddef.h>

#include "xquery_flwor_internal.h"
#include "xquery_update_internal.h"

/*
 * XQuery native symbol table (docs/BYTECODE.md, Task 3).
 *
 * Lives in its own translation unit so linking XQuery never pulls in XSLT
 * or optional feature code (D184, D227).
 */

static const sxml_native_function_view *const xquery_extra_views[] = {
    &sxml_xquery_put_functions,
};

static const sxml_native_function *const xquery_internal_rows[] = {
    &sxml_xquery_group_by_function,
    &sxml_xquery_window_function,
    &sxml_xquery_insert_function,
    &sxml_xquery_delete_function,
    &sxml_xquery_replace_function,
    &sxml_xquery_rename_function,
    &sxml_xquery_copy_function,
    &sxml_xquery_modify_copies_function,
};

static const sxml_native_symbol_table xquery_table = {
    .language = SXML_LANGUAGE_XQUERY,
    .get_library_parts = sxml_function_library_xquery_parts,
    .extra_views = {.native_function_views = xquery_extra_views,
                    .native_function_view_count =
                        sizeof(xquery_extra_views) / sizeof(xquery_extra_views[0])},
    .get_common_internals = sxml_native_common_internal_functions,
    .language_internals = {.native_functions = xquery_internal_rows,
                           .native_function_count =
                               sizeof(xquery_internal_rows) / sizeof(xquery_internal_rows[0])}};

const sxml_native_symbol_table *sxml_native_symbols_xquery(void) {
    return &xquery_table;
}
