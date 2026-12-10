#pragma once

#include "sxml/memory.h"
#include "sxml/status.h"
#include "sxml/string.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Compiled multi-mode byte-equivalence-class DFA lexer (D339, urn:sxml:lex).
 *
 * Compiles declarative regex rules per mode via iterative Thompson NFA
 * construction (no C recursion, D71), byte equivalence class alphabet
 * compression, and subset construction with dual start states for
 * beginning-of-line (bol) rules. Runtime matching runs a tight byte-level
 * DFA loop with maximal munch and first-rule tie-breaking.
 *
 * Internal to sxml.
 */

typedef enum sxml_lex_error {
    SXML_LEX_ERROR_NONE = 0,
    SXML_LEX_ERROR_INVALID_SPEC,
    SXML_LEX_ERROR_NON_REGULAR_PATTERN,
    SXML_LEX_ERROR_UNKNOWN_MODE,
    SXML_LEX_ERROR_PATTERN_TOO_COMPLEX,
    SXML_LEX_ERROR_UNMATCHED,
} sxml_lex_error;

typedef enum sxml_lex_mode_action {
    SXML_LEX_MODE_ACTION_NONE = 0,
    SXML_LEX_MODE_ACTION_GOTO,
    SXML_LEX_MODE_ACTION_PUSH,
    SXML_LEX_MODE_ACTION_POP,
} sxml_lex_mode_action;

typedef struct sxml_lex_rule_spec {
    sxml_byte_view kind;
    sxml_byte_view pattern;
    bool skip;
    bool has_emit;
    sxml_byte_view emit;
    bool at_beginning_of_line;
    sxml_lex_mode_action action;
    sxml_byte_view target_mode_name;
} sxml_lex_rule_spec;

typedef struct sxml_lex_mode_spec {
    sxml_byte_view name;
    const sxml_lex_rule_spec *rules;
    size_t rule_count;
} sxml_lex_mode_spec;

typedef struct sxml_lex_compile_spec {
    const sxml_lex_mode_spec *modes;
    size_t mode_count;
    sxml_byte_view initial_mode_name;
} sxml_lex_compile_spec;

/* Compiled rule metadata kept inside a compiled mode. */
typedef struct sxml_lex_compiled_rule {
    uint8_t *kind_bytes;
    size_t kind_length;
    bool skip;
    bool has_emit;
    uint8_t *emit_bytes;
    size_t emit_length;
    sxml_lex_mode_action action;
    uint32_t target_mode_index;
} sxml_lex_compiled_rule;

/* Compiled DFA for one lexical mode. State 0 is the dead/trap state. */
typedef struct sxml_lex_compiled_mode {
    uint8_t *name_bytes;
    size_t name_length;
    sxml_lex_compiled_rule *rules;
    size_t rule_count;
    uint8_t byte_to_class[256];
    uint32_t class_count;
    uint32_t state_count;
    uint32_t start_state_bol;
    uint32_t start_state_non_bol;
    bool has_bol_rules;
    /* state_count * class_count entries; state 0 rows are all 0. */
    uint32_t *transitions;
    /* state_count entries; UINT32_MAX when non-accepting, else winning rule. */
    uint32_t *accept_rules;
} sxml_lex_compiled_mode;

/* Reference-counted compiled multi-mode lexer shared across function items. */
typedef struct sxml_compiled_lexer {
    sxml_allocator allocator;
    uint64_t reference_count;
    uint32_t initial_mode_index;
    sxml_lex_compiled_mode *modes;
    size_t mode_count;
} sxml_compiled_lexer;

typedef struct sxml_lex_compile_result {
    sxml_compiled_lexer *lexer;
    sxml_lex_error lex_error;
} sxml_lex_compile_result;

typedef struct sxml_lex_match_request {
    sxml_byte_view text;
    size_t byte_offset;
    uint32_t mode_index;
    bool is_at_line_start;
} sxml_lex_match_request;

typedef struct sxml_lex_match_result {
    uint32_t rule_index;
    size_t end_byte_offset;
} sxml_lex_match_result;

SXML_NODISCARD sxml_status sxml_compiled_lexer_create(
    sxml_allocator allocator, const sxml_lex_compile_spec *spec,
    sxml_lex_compile_result *result_out);

void sxml_compiled_lexer_retain(sxml_compiled_lexer *lexer);

void sxml_compiled_lexer_release(sxml_compiled_lexer *lexer);

bool sxml_compiled_lexer_find_mode(const sxml_compiled_lexer *lexer,
                                   sxml_byte_view mode_name,
                                   uint32_t *mode_index_out);

bool sxml_compiled_lexer_match(const sxml_compiled_lexer *lexer,
                               sxml_lex_match_request request,
                               sxml_lex_match_result *result_out);
