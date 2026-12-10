#include "native_symbols_internal.h"

#include <stddef.h>

/*
 * XPath native symbol table (docs/BYTECODE.md, Task 3).
 *
 * Lives in its own translation unit so linking XPath never pulls in XQuery,
 * XSLT, or optional feature code (D184, D227).
 */

static const sxml_native_symbol_table xpath_table = {
    .language = SXML_LANGUAGE_XPATH,
    .get_library_parts = sxml_function_library_xpath_parts,
    .extra_views = {.native_function_views = NULL, .native_function_view_count = 0},
    .get_common_internals = sxml_native_common_internal_functions,
    .language_internals = {.native_functions = NULL, .native_function_count = 0}};

const sxml_native_symbol_table *sxml_native_symbols_xpath(void) {
    return &xpath_table;
}
