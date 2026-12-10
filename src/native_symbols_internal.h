#pragma once

#include <stdint.h>

#include "function_library_parts_internal.h"
#include "optional_feature_internal.h"
#include "sxml/status.h"

/*
 * Per-language and per-feature native symbol registry (docs/BYTECODE.md,
 * Task 3). Internal to sxml.
 *
 * Maps a runtime `const sxml_native_function *` pointer to a compact,
 * deterministic `(domain, group_index, row_index)` identifier for binary
 * program containers, and resolves it back in O(1) without pulling in
 * unused languages or optional features at link time (D184, D227).
 *
 * Each language table lives in its own translation unit:
 *   - src/native_symbols_xpath.c  -> sxml_native_symbols_xpath()
 *   - src/native_symbols_xquery.c -> sxml_native_symbols_xquery()
 *   - src/native_symbols_xslt.c   -> sxml_native_symbols_xslt()
 *
 * Optional feature rows are never referenced by any language table; encode
 * and decode inspect processor->optional_features directly.
 */

struct sxml_processor;

typedef enum sxml_native_symbol_domain {
    SXML_NATIVE_SYMBOL_DOMAIN_NONE = 0,
    /* Row row_index of registered library part group_index in the table's
       language (sxml_function_library_<language>_parts()). */
    SXML_NATIVE_SYMBOL_DOMAIN_LIBRARY_PART = 1,
    /* Row row_index of extra view group_index in the table's language
       (for example fn:put in XQuery, key/accumulator rows in XSLT). */
    SXML_NATIVE_SYMBOL_DOMAIN_EXTRA_VIEW = 2,
    /* Row row_index of common compiler-internal native rows (group_index 0). */
    SXML_NATIVE_SYMBOL_DOMAIN_COMMON_INTERNAL = 3,
    /* Row row_index of language-specific internal native rows (group_index 0). */
    SXML_NATIVE_SYMBOL_DOMAIN_LANGUAGE_INTERNAL = 4,
    /* Row row_index of optional feature (sxml_optional_feature_kind)group_index's
       library_functions view. */
    SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE = 5,
    /* Row row_index of optional feature (sxml_optional_feature_kind)group_index's
       internal_functions pointer view (for example Full Text rows). */
    SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE_INTERNAL = 6,
} sxml_native_symbol_domain;

typedef struct sxml_native_symbol {
    sxml_native_symbol_domain domain;
    uint16_t group_index;
    uint16_t row_index;
} sxml_native_symbol;

typedef struct sxml_native_symbol_table {
    sxml_language language;
    const sxml_native_function_view_list *(*get_library_parts)(void);
    sxml_native_function_view_list extra_views;
    sxml_native_function_pointer_view (*get_common_internals)(void);
    sxml_native_function_pointer_view language_internals;
} sxml_native_symbol_table;

/* Resolution context for encoding or decoding native symbols. */
typedef struct sxml_native_symbol_context {
    const sxml_native_symbol_table *table;
    const struct sxml_processor *processor;
} sxml_native_symbol_context;

/* Encoding outcome: the resolved symbol plus a single-bit mask when the row
   belongs to an optional feature (0 otherwise). */
typedef struct sxml_native_symbol_encoding {
    sxml_native_symbol symbol;
    uint32_t optional_feature_bit;
} sxml_native_symbol_encoding;

/* Common compiler-internal native rows shared by XPath, XQuery, and XSLT.
   Defined in src/native_symbols.c. */
sxml_native_function_pointer_view sxml_native_common_internal_functions(void);

/* Per-language static tables, each in its own translation unit (D227). */
const sxml_native_symbol_table *sxml_native_symbols_xpath(void);
const sxml_native_symbol_table *sxml_native_symbols_xquery(void);
const sxml_native_symbol_table *sxml_native_symbols_xslt(void);

/* Encodes native_function into a stable symbol. Returns SXML_STATUS_OK on
   match, SXML_STATUS_INVALID_ARGUMENT on NULL inputs, or
   SXML_STATUS_UNSUPPORTED_FEATURE when the pointer is not registered in
   table or the processor's enabled optional features. */
SXML_NODISCARD sxml_status sxml_native_symbol_encode(
    const sxml_native_symbol_context *context, const sxml_native_function *native_function,
    sxml_native_symbol_encoding *encoding);

/* Decodes symbol back to its static sxml_native_function row. Returns
   SXML_STATUS_OK on success, SXML_STATUS_UNSUPPORTED_FEATURE when an
   optional feature required by the symbol is not enabled on processor, or
   SXML_STATUS_MALFORMED_INPUT when the domain or indices are out of range. */
SXML_NODISCARD sxml_status sxml_native_symbol_decode(
    const sxml_native_symbol_context *context, sxml_native_symbol symbol,
    const sxml_native_function **native_function);

/* Deterministic 64-bit FNV-1a fingerprint over a language's library parts,
   extra views, and internal tables. Stored in container headers to detect
   table layout drift across builds. */
uint64_t sxml_native_symbol_table_fingerprint(const sxml_native_symbol_table *table);

/* Deterministic 64-bit FNV-1a fingerprint over the enabled optional features
   indicated by feature_mask on processor. */
uint64_t sxml_native_symbol_features_fingerprint(const struct sxml_processor *processor,
                                                 uint32_t feature_mask);
