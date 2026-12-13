/*
 * The lex:* extension module in urn:sxml:lex (D339): lex:compile,
 * lex:tokenize, lex:next, and lex:scan-until.
 *
 * Served only when the processor configuration names sxml_lex_feature()
 * (included in sxml_all_optional_features(), D272); without the feature
 * the functions are absent (XPST0017). Not a registered core library part
 * (D191).
 */
#include "evaluator_internal.h"
#include "function_library_core_internal.h"
#include "lex_internal.h"
#include "memory_internal.h"
#include "optional_feature_internal.h"
#include "processor_internal.h"
#include "sxml/name.h"
#include "sxml/processor.h"
#include "sxml/string.h"
#include "xdm_internal.h"
#include "xdm_map_internal.h"

#include <stdalign.h>
#include <stdio.h>
#include <string.h>

/* --------------------------------------------------------------- Errors */

typedef struct lex_error_text {
    sxml_byte_view local_name;
    sxml_byte_view description;
} lex_error_text;

static sxml_status lex_report_error(const sxml_function_call *call,
                                    lex_error_text error_text) {
    if (call->error_record != NULL) {
        *call->error_record = (sxml_error_record){
            .code =
                {.namespace_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:sxml:lex"),
                 .local_name = error_text.local_name,
                 .namespace_prefix = SXML_BYTE_VIEW_FROM_LITERAL("lex")},
            .value = NULL,
            .diagnostic = {.description = error_text.description,
                           .location = {.source_name = {.bytes = NULL,
                                                        .byte_count = 0},
                                        .line_number = 0,
                                        .column_number = 0,
                                        .byte_offset = 0}}};
    }
    return SXML_STATUS_DYNAMIC_ERROR;
}

static sxml_status lex_report_compile_error(const sxml_function_call *call,
                                            sxml_lex_error lex_error) {
    if (lex_error == SXML_LEX_ERROR_NON_REGULAR_PATTERN) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("non-regular-pattern"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Lexer rules must be regular expressions without "
                    "backreferences, lookaround, lazy quantifiers, or "
                    "anchors")});
    }
    if (lex_error == SXML_LEX_ERROR_UNKNOWN_MODE) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("unknown-mode"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "The referenced lexical mode is not defined in this "
                    "lexer")});
    }
    if (lex_error == SXML_LEX_ERROR_PATTERN_TOO_COMPLEX) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("pattern-too-complex"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "The compiled lexer exceeded the maximum NFA or DFA state "
                    "limit")});
    }
    return lex_report_error(
        call,
        (lex_error_text){
            .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                "Invalid lexer specification or rule definition")});
}

/* ----------------------------------------------------- Common helpers */

static sxml_allocator lex_call_allocator(const sxml_function_call *call) {
    if (call->dynamic_context != NULL) {
        return call->dynamic_context->allocator;
    }
    return sxml_default_allocator();
}

static sxml_sequence lex_call_argument(const sxml_function_call *call,
                                       size_t argument_index) {
    if (argument_index >= call->arguments.sequence_count) {
        return sxml_sequence_empty();
    }
    return call->arguments.sequences[argument_index];
}

static bool lex_bytes_equal(sxml_byte_view first, sxml_byte_view second) {
    return first.byte_count == second.byte_count &&
           (first.byte_count == 0 ||
            memcmp(first.bytes, second.bytes, first.byte_count) == 0);
}

static sxml_status lex_make_string_item(sxml_item_heap *item_heap,
                                        sxml_byte_view utf8,
                                        sxml_item *item_out) {
    sxml_sequence sequence = sxml_sequence_empty();
    const sxml_status status =
        sxml_function_library_make_string(item_heap, utf8, &sequence);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *item_out = sequence.content;
    return SXML_STATUS_OK;
}

typedef struct lex_single_item_result {
    bool is_present;
    bool is_multiple;
    sxml_item item;
} lex_single_item_result;

static sxml_status lex_read_single_item(const sxml_function_call *call,
                                        sxml_sequence sequence,
                                        lex_single_item_result *result_out) {
    *result_out = (lex_single_item_result){0};
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(sequence);
    sxml_iteration_step first_step = {.has_item = false};
    sxml_status status = sxml_sequence_iterator_next(
        &iterator, call->error_record, &first_step);
    if (status != SXML_STATUS_OK || !first_step.has_item) {
        return status;
    }
    sxml_iteration_step second_step = {.has_item = false};
    status = sxml_sequence_iterator_next(&iterator, call->error_record,
                                         &second_step);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (second_step.has_item) {
        result_out->is_multiple = true;
        return SXML_STATUS_OK;
    }
    result_out->is_present = true;
    result_out->item = first_step.item;
    return SXML_STATUS_OK;
}

static bool lex_item_as_string_bytes(sxml_item item, sxml_byte_view *bytes_out) {
    sxml_atomic_datum datum = {0};
    if (sxml_item_get_kind(item) != SXML_ITEM_KIND_ATOMIC ||
        sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_STRING) {
        return false;
    }
    *bytes_out = datum.datum_details.string.utf8;
    return true;
}

static bool lex_item_as_string(sxml_item item, sxml_string *string_out) {
    sxml_atomic_datum datum = {0};
    if (sxml_item_get_kind(item) != SXML_ITEM_KIND_ATOMIC ||
        sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_STRING) {
        return false;
    }
    *string_out = datum.datum_details.string;
    return true;
}

typedef struct lex_boolean_value {
    bool flag;
} lex_boolean_value;

static bool lex_item_as_boolean(sxml_item item, lex_boolean_value *output) {
    sxml_atomic_datum datum = {0};
    if (sxml_item_get_kind(item) != SXML_ITEM_KIND_ATOMIC ||
        sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_BOOLEAN) {
        return false;
    }
    output->flag = datum.datum_details.boolean;
    return true;
}

static bool lex_item_as_integer(sxml_item item, int64_t *integer_out) {
    sxml_atomic_datum datum = {0};
    if (sxml_item_get_kind(item) != SXML_ITEM_KIND_ATOMIC ||
        sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_INTEGER) {
        return false;
    }
    *integer_out = datum.datum_details.integer;
    return true;
}

static size_t lex_count_codepoints(sxml_byte_view bytes) {
    size_t count = 0;
    for (size_t index = 0; index < bytes.byte_count; index += 1U) {
        if ((bytes.bytes[index] & 0xC0U) != 0x80U) {
            count += 1U;
        }
    }
    return count;
}

typedef struct lex_line_position {
    uint64_t line;
    uint64_t column;
} lex_line_position;

static void lex_advance_position(lex_line_position *position,
                                 sxml_byte_view bytes) {
    for (size_t index = 0; index < bytes.byte_count; index += 1U) {
        const uint8_t current = bytes.bytes[index];
        if (current == '\n') {
            position->line += 1U;
            position->column = 1U;
        } else if (current == '\r') {
            position->line += 1U;
            position->column = 1U;
            if (index + 1U < bytes.byte_count &&
                bytes.bytes[index + 1U] == '\n') {
                index += 1U;
            }
        } else if ((current & 0xC0U) != 0x80U) {
            position->column += 1U;
        }
    }
}

/* ------------------------------------------- Mode stack & cursor */

typedef struct lex_mode_stack {
    sxml_allocator allocator;
    uint32_t inline_modes[32];
    uint32_t *heap_modes;
    size_t count;
    size_t capacity;
} lex_mode_stack;

typedef struct lex_initial_modes {
    const uint32_t *modes;
    size_t count;
} lex_initial_modes;

static void lex_mode_stack_initialize(lex_mode_stack *stack,
                                      sxml_allocator allocator) {
    stack->allocator = allocator;
    stack->heap_modes = NULL;
    stack->count = 0;
    stack->capacity = 32U;
}

static void lex_mode_stack_release(lex_mode_stack *stack) {
    sxml_allocator_release(stack->allocator, stack->heap_modes);
    stack->heap_modes = NULL;
    stack->count = 0;
}

static const uint32_t *lex_mode_stack_data(const lex_mode_stack *stack) {
    return stack->heap_modes != NULL ? stack->heap_modes : stack->inline_modes;
}

static uint32_t *lex_mode_stack_mutable_data(lex_mode_stack *stack) {
    return stack->heap_modes != NULL ? stack->heap_modes : stack->inline_modes;
}

static uint32_t lex_mode_stack_current(const lex_mode_stack *stack) {
    return lex_mode_stack_data(stack)[stack->count - 1U];
}

static sxml_status lex_mode_stack_push(lex_mode_stack *stack,
                                       uint32_t mode_index) {
    if (stack->count == stack->capacity) {
        size_t new_capacity = 0;
        size_t byte_count = 0;
        sxml_status status = sxml_size_multiply(stack->capacity, 2U, &new_capacity);
        if (status == SXML_STATUS_OK) {
            status = sxml_size_multiply(new_capacity, sizeof(uint32_t), &byte_count);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        void *memory = NULL;
        status = sxml_allocator_allocate(
            stack->allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = alignof(uint32_t)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        memcpy(memory, lex_mode_stack_data(stack),
               stack->count * sizeof(uint32_t));
        sxml_allocator_release(stack->allocator, stack->heap_modes);
        stack->heap_modes = memory;
        stack->capacity = new_capacity;
    }
    lex_mode_stack_mutable_data(stack)[stack->count] = mode_index;
    stack->count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status lex_mode_stack_apply(lex_mode_stack *stack,
                                        const sxml_lex_compiled_rule *rule) {
    if (rule->action == SXML_LEX_MODE_ACTION_NONE) {
        return SXML_STATUS_OK;
    }
    if (rule->action == SXML_LEX_MODE_ACTION_GOTO) {
        lex_mode_stack_mutable_data(stack)[stack->count - 1U] =
            rule->target_mode_index;
        return SXML_STATUS_OK;
    }
    if (rule->action == SXML_LEX_MODE_ACTION_POP) {
        if (stack->count > 1U) {
            stack->count -= 1U;
        }
        return SXML_STATUS_OK;
    }
    return lex_mode_stack_push(stack, rule->target_mode_index);
}

typedef struct lex_mode_stack_export {
    const sxml_compiled_lexer *lexer;
    const lex_mode_stack *stack;
} lex_mode_stack_export;

static sxml_status lex_mode_stack_make_array(sxml_item_heap *item_heap,
                                             lex_mode_stack_export source,
                                             sxml_item *array_out) {
    const size_t depth = source.stack->count;
    const uint32_t *modes = lex_mode_stack_data(source.stack);
    sxml_sequence inline_members[32];
    sxml_sequence *members = inline_members;
    void *heap_members = NULL;
    if (depth > 32U) {
        size_t byte_count = 0;
        sxml_status status =
            sxml_size_multiply(depth, sizeof(sxml_sequence), &byte_count);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        status = sxml_allocator_allocate(
            source.stack->allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = alignof(sxml_sequence)},
            &heap_members);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        members = heap_members;
    }

    size_t built = 0;
    sxml_status status = SXML_STATUS_OK;
    for (size_t index = 0; index < depth; index += 1U) {
        const sxml_lex_compiled_mode *mode = &source.lexer->modes[modes[index]];
        sxml_item mode_item = {0};
        status = lex_make_string_item(
            item_heap,
            (sxml_byte_view){.bytes = mode->name_bytes,
                             .byte_count = mode->name_length},
            &mode_item);
        if (status != SXML_STATUS_OK) {
            break;
        }
        members[index] = sxml_sequence_from_item(mode_item);
        built = index + 1U;
    }

    if (status == SXML_STATUS_OK) {
        status = sxml_array_make(
            item_heap,
            (sxml_sequence_view){.sequences = members, .sequence_count = depth},
            array_out);
    }
    for (size_t index = 0; index < built; index += 1U) {
        sxml_sequence_release(members[index]);
    }
    sxml_allocator_release(source.stack->allocator, heap_members);
    return status;
}

typedef struct lex_cursor_init {
    const sxml_compiled_lexer *lexer;
    sxml_item text_item;
    sxml_string text_string;
    size_t start_codepoint;
    lex_initial_modes initial_modes;
    bool tracks_positions;
} lex_cursor_init;

typedef struct lex_cursor {
    const sxml_compiled_lexer *lexer;
    sxml_byte_view utf8;
    bool is_ascii;
    bool tracks_positions;
    size_t start_byte;
    size_t byte_offset;
    size_t codepoint_offset;
    bool is_at_line_start;
    lex_line_position line_position;
    lex_mode_stack mode_stack;
    uint64_t tokens_since_charge;
} lex_cursor;

typedef struct lex_step_token {
    bool has_token;
    uint32_t mode_index;
    uint32_t rule_index;
    const sxml_lex_compiled_rule *rule;
    size_t start_byte;
    size_t end_byte;
    size_t start_codepoint;
    size_t codepoint_count;
    lex_line_position start_position;
} lex_step_token;

static sxml_status lex_cursor_initialize(sxml_allocator allocator,
                                         const lex_cursor_init *init,
                                         lex_cursor *cursor) {
    memset(cursor, 0, sizeof(*cursor));
    cursor->lexer = init->lexer;
    cursor->utf8 = init->text_string.utf8;
    cursor->is_ascii = init->text_string.is_ascii;
    cursor->tracks_positions = init->tracks_positions;
    lex_mode_stack_initialize(&cursor->mode_stack, allocator);

    sxml_status status = SXML_STATUS_OK;
    if (init->initial_modes.count > 0) {
        for (size_t index = 0; index < init->initial_modes.count; index += 1U) {
            status = lex_mode_stack_push(&cursor->mode_stack,
                                         init->initial_modes.modes[index]);
            if (status != SXML_STATUS_OK) {
                lex_mode_stack_release(&cursor->mode_stack);
                return status;
            }
        }
    } else {
        status = lex_mode_stack_push(&cursor->mode_stack,
                                     init->lexer->initial_mode_index);
        if (status != SXML_STATUS_OK) {
            lex_mode_stack_release(&cursor->mode_stack);
            return status;
        }
    }

    const size_t start_cp_zero = init->start_codepoint - 1U;
    cursor->start_byte = sxml_string_byte_offset_at(
        &(sxml_codepoint_offset_request){
            .source_item = init->text_item,
            .source_string = init->text_string,
            .codepoint_index = start_cp_zero});
    cursor->byte_offset = cursor->start_byte;
    cursor->codepoint_offset =
        cursor->start_byte >= cursor->utf8.byte_count
            ? init->text_string.codepoint_count + 1U
            : init->start_codepoint;
    cursor->line_position = (lex_line_position){.line = 1U, .column = 1U};
    if (cursor->tracks_positions && cursor->start_byte > 0) {
        lex_advance_position(
            &cursor->line_position,
            (sxml_byte_view){.bytes = cursor->utf8.bytes,
                             .byte_count = cursor->start_byte});
    }
    cursor->is_at_line_start =
        cursor->byte_offset == 0 ||
        cursor->utf8.bytes[cursor->byte_offset - 1U] == '\n' ||
        cursor->utf8.bytes[cursor->byte_offset - 1U] == '\r';
    return SXML_STATUS_OK;
}

static void lex_cursor_release(lex_cursor *cursor) {
    lex_mode_stack_release(&cursor->mode_stack);
}

static sxml_status lex_cursor_step(const sxml_function_call *call,
                                   lex_cursor *cursor,
                                   lex_step_token *token_out) {
    memset(token_out, 0, sizeof(*token_out));
    if (cursor->byte_offset >= cursor->utf8.byte_count) {
        return SXML_STATUS_OK;
    }

    const uint32_t mode_index = lex_mode_stack_current(&cursor->mode_stack);
    sxml_lex_match_result match = {0};
    if (!sxml_compiled_lexer_match(
            cursor->lexer,
            (sxml_lex_match_request){
                .text = cursor->utf8,
                .byte_offset = cursor->byte_offset,
                .mode_index = mode_index,
                .is_at_line_start = cursor->is_at_line_start},
            &match)) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("unmatched"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "No lexer rule matched the input at the current offset")});
    }

    const sxml_lex_compiled_rule *rule =
        &cursor->lexer->modes[mode_index].rules[match.rule_index];
    const sxml_byte_view matched_bytes = {
        .bytes = cursor->utf8.bytes + cursor->byte_offset,
        .byte_count = match.end_byte_offset - cursor->byte_offset};
    const size_t token_codepoints =
        cursor->is_ascii ? matched_bytes.byte_count
                         : lex_count_codepoints(matched_bytes);

    token_out->has_token = true;
    token_out->mode_index = mode_index;
    token_out->rule_index = match.rule_index;
    token_out->rule = rule;
    token_out->start_byte = cursor->byte_offset;
    token_out->end_byte = match.end_byte_offset;
    token_out->start_codepoint = cursor->codepoint_offset;
    token_out->codepoint_count = token_codepoints;
    token_out->start_position = cursor->line_position;

    if (cursor->tracks_positions) {
        lex_advance_position(&cursor->line_position, matched_bytes);
    }
    cursor->codepoint_offset += token_codepoints;
    cursor->byte_offset = match.end_byte_offset;
    cursor->is_at_line_start =
        cursor->utf8.bytes[cursor->byte_offset - 1U] == '\n' ||
        cursor->utf8.bytes[cursor->byte_offset - 1U] == '\r';

    sxml_status status = lex_mode_stack_apply(&cursor->mode_stack, rule);
    if (status == SXML_STATUS_OK) {
        cursor->tokens_since_charge += 1U;
        if (cursor->tokens_since_charge >= 64U) {
            status = sxml_function_library_charge_steps(call, 1U);
            cursor->tokens_since_charge = 0;
        }
    }
    return status;
}

/* ------------------------------------------- Structural record types */

static sxml_status lex_register_record_type(sxml_item_heap *item_heap,
                                            sxml_record_field_view fields,
                                            sxml_type_identifier *type_out) {
    return sxml_type_registry_register_item_type(
        sxml_item_heap_get_type_registry(item_heap),
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_RECORD,
            .variety_details = {.record_type = {.is_any_record = false,
                                                .is_nominative = false,
                                                .record_fields = fields}}},
        type_out);
}

static sxml_status lex_token_record_type(sxml_item_heap *item_heap,
                                         sxml_type_identifier *type_out) {
    const sxml_sequence_type string_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_record_field fields[2] = {
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("kind"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("value"),
         .field_type = string_type},
    };
    return lex_register_record_type(
        item_heap,
        (sxml_record_field_view){.record_fields = fields,
                                 .record_field_count = 2U},
        type_out);
}

static sxml_status lex_positioned_token_record_type(
    sxml_item_heap *item_heap, sxml_type_identifier *type_out) {
    const sxml_sequence_type string_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type integer_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_record_field fields[5] = {
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("kind"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("value"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("offset"),
         .field_type = integer_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("line"),
         .field_type = integer_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("column"),
         .field_type = integer_type},
    };
    return lex_register_record_type(
        item_heap,
        (sxml_record_field_view){.record_fields = fields,
                                 .record_field_count = 5U},
        type_out);
}

static sxml_status lex_next_record_type(sxml_item_heap *item_heap,
                                        sxml_type_identifier *type_out) {
    const sxml_sequence_type string_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type integer_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type array_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_ARRAY),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_record_field fields[6] = {
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("kind"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("value"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("offset"),
         .field_type = integer_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("next-offset"),
         .field_type = integer_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("mode"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("mode-stack"),
         .field_type = array_type},
    };
    return lex_register_record_type(
        item_heap,
        (sxml_record_field_view){.record_fields = fields,
                                 .record_field_count = 6U},
        type_out);
}

static sxml_status lex_trigger_token_record_type(
    sxml_item_heap *item_heap, sxml_type_identifier *type_out) {
    const sxml_sequence_type string_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type integer_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_record_field fields[4] = {
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("kind"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("value"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("offset"),
         .field_type = integer_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("next-offset"),
         .field_type = integer_type},
    };
    return lex_register_record_type(
        item_heap,
        (sxml_record_field_view){.record_fields = fields,
                                 .record_field_count = 4U},
        type_out);
}

static sxml_status lex_scan_until_record_type(sxml_item_heap *item_heap,
                                              sxml_type_identifier *type_out) {
    const sxml_sequence_type string_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type integer_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type optional_map_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_MAP),
        .occurrence = SXML_OCCURRENCE_ZERO_OR_ONE};
    const sxml_sequence_type array_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_ARRAY),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_record_field fields[5] = {
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("passthrough"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("token"),
         .field_type = optional_map_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("next-offset"),
         .field_type = integer_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("mode"),
         .field_type = string_type},
        {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("mode-stack"),
         .field_type = array_type},
    };
    return lex_register_record_type(
        item_heap,
        (sxml_record_field_view){.record_fields = fields,
                                 .record_field_count = 5U},
        type_out);
}

/* ------------------------------------------- Forward declarations */

typedef struct lex_tokenize_request {
    const sxml_compiled_lexer *lexer;
    sxml_item text_item;
    sxml_string text_string;
    lex_initial_modes initial_modes;
    size_t start_codepoint;
    bool includes_positions;
    bool outputs_xml;
    bool has_stop_kind;
    sxml_byte_view stop_kind;
} lex_tokenize_request;

typedef struct lex_next_request {
    const sxml_compiled_lexer *lexer;
    sxml_item text_item;
    sxml_string text_string;
    size_t start_codepoint;
    lex_initial_modes initial_modes;
} lex_next_request;

typedef struct lex_scan_until_request {
    const sxml_compiled_lexer *lexer;
    sxml_item text_item;
    sxml_string text_string;
    size_t start_codepoint;
    sxml_item triggers_map;
    lex_initial_modes initial_modes;
    bool collects_passthrough;
} lex_scan_until_request;

static sxml_status lex_execute_tokenize(const sxml_function_call *call,
                                        const lex_tokenize_request *request,
                                        sxml_sequence *result);
static sxml_status lex_execute_next(const sxml_function_call *call,
                                    const lex_next_request *request,
                                    sxml_sequence *result);
static sxml_status lex_execute_scan_until(const sxml_function_call *call,
                                          const lex_scan_until_request *request,
                                          sxml_sequence *result);

/* ------------------------------------------- Bound function items */

static void lex_retain_lexer_state(void *state) {
    sxml_compiled_lexer_retain(state);
}

static void lex_release_lexer_state(void *state) {
    sxml_compiled_lexer_release(state);
}

static sxml_status lex_bound_tokenize(void *state,
                                      const sxml_function_call *call,
                                      sxml_sequence *result) {
    const sxml_compiled_lexer *lexer = state;
    lex_single_item_result text_argument = {0};
    const sxml_status status =
        lex_read_single_item(call, lex_call_argument(call, 0), &text_argument);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_string text_string = {0};
    if (!text_argument.is_present ||
        !lex_item_as_string(text_argument.item, &text_string)) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "tokenize expects a string input")});
    }
    return lex_execute_tokenize(
        call,
        &(lex_tokenize_request){
            .lexer = lexer,
            .text_item = text_argument.item,
            .text_string = text_string,
            .initial_modes = {.modes = NULL, .count = 0},
            .start_codepoint = 1U,
            .includes_positions = false,
            .outputs_xml = false,
            .has_stop_kind = false},
        result);
}

static sxml_status lex_bound_next(void *state, const sxml_function_call *call,
                                  sxml_sequence *result) {
    const sxml_compiled_lexer *lexer = state;
    lex_single_item_result text_argument = {0};
    sxml_status status =
        lex_read_single_item(call, lex_call_argument(call, 0), &text_argument);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_single_item_result offset_argument = {0};
    status = lex_read_single_item(call, lex_call_argument(call, 1),
                                  &offset_argument);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_string text_string = {0};
    int64_t offset_value = 0;
    if (!text_argument.is_present ||
        !lex_item_as_string(text_argument.item, &text_string) ||
        !offset_argument.is_present ||
        !lex_item_as_integer(offset_argument.item, &offset_value) ||
        offset_value < 1) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "next expects a string and a 1-based offset")});
    }
    return lex_execute_next(
        call,
        &(lex_next_request){
            .lexer = lexer,
            .text_item = text_argument.item,
            .text_string = text_string,
            .start_codepoint = (size_t)offset_value,
            .initial_modes = {.modes = NULL, .count = 0}},
        result);
}

static sxml_status lex_bound_scan_until(void *state,
                                        const sxml_function_call *call,
                                        sxml_sequence *result) {
    const sxml_compiled_lexer *lexer = state;
    lex_single_item_result text_argument = {0};
    sxml_status status =
        lex_read_single_item(call, lex_call_argument(call, 0), &text_argument);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_single_item_result offset_argument = {0};
    status = lex_read_single_item(call, lex_call_argument(call, 1),
                                  &offset_argument);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_single_item_result triggers_argument = {0};
    status = lex_read_single_item(call, lex_call_argument(call, 2),
                                  &triggers_argument);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_string text_string = {0};
    int64_t offset_value = 0;
    if (!text_argument.is_present ||
        !lex_item_as_string(text_argument.item, &text_string) ||
        !offset_argument.is_present ||
        !lex_item_as_integer(offset_argument.item, &offset_value) ||
        offset_value < 1 || !triggers_argument.is_present ||
        sxml_item_get_kind(triggers_argument.item) != SXML_ITEM_KIND_MAP) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "scan-until expects a string, a 1-based offset, and a "
                    "triggers map")});
    }
    return lex_execute_scan_until(
        call,
        &(lex_scan_until_request){
            .lexer = lexer,
            .text_item = text_argument.item,
            .text_string = text_string,
            .start_codepoint = (size_t)offset_value,
            .triggers_map = triggers_argument.item,
            .initial_modes = {.modes = NULL, .count = 0},
            .collects_passthrough = true},
        result);
}

static const sxml_function_body_operations lex_tokenize_body_operations = {
    .call = lex_bound_tokenize,
    .retain = lex_retain_lexer_state,
    .release = lex_release_lexer_state,
};

static const sxml_function_body_operations lex_next_body_operations = {
    .call = lex_bound_next,
    .retain = lex_retain_lexer_state,
    .release = lex_release_lexer_state,
};

static const sxml_function_body_operations lex_scan_until_body_operations = {
    .call = lex_bound_scan_until,
    .retain = lex_retain_lexer_state,
    .release = lex_release_lexer_state,
};

/* Extracts the compiled lexer pointer from a compiled lexer record map. */
static sxml_status lex_extract_lexer(const sxml_function_call *call,
                                     sxml_item lexer_map,
                                     const sxml_compiled_lexer **lexer_out) {
    *lexer_out = NULL;
    if (sxml_item_get_kind(lexer_map) != SXML_ITEM_KIND_MAP) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Expected a compiled lexer returned by lex:compile")});
    }
    sxml_item tokenize_key = {0};
    sxml_status status = lex_make_string_item(
        call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("tokenize"), &tokenize_key);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_lookup lookup = {0};
    status = sxml_map_find(lexer_map, tokenize_key, &lookup);
    sxml_item_release(tokenize_key);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!lookup.is_found) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Expected a compiled lexer returned by lex:compile")});
    }
    lex_single_item_result function_result = {0};
    status = lex_read_single_item(call, lookup.entry.value, &function_result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!function_result.is_present ||
        sxml_item_get_kind(function_result.item) != SXML_ITEM_KIND_FUNCTION) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Expected a compiled lexer returned by lex:compile")});
    }
    sxml_function_item_description description = {0};
    status = sxml_function_item_describe(function_result.item, &description);
    if (status != SXML_STATUS_OK ||
        description.body.operations != &lex_tokenize_body_operations ||
        description.body.state == NULL) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Expected a compiled lexer returned by lex:compile")});
    }
    *lexer_out = description.body.state;
    return SXML_STATUS_OK;
}

/* ------------------------------------------- Slice & XML helpers */

typedef struct lex_slice_span {
    sxml_item text_item;
    sxml_string text_string;
    size_t start_byte;
    size_t end_byte;
    bool has_codepoint_count;
    size_t codepoint_count;
} lex_slice_span;

static sxml_status lex_make_text_slice(sxml_item_heap *item_heap,
                                       lex_slice_span span,
                                       sxml_item *item_out) {
    return sxml_atomic_item_make_string_slice(
        item_heap,
        &(sxml_string_slice_request){
            .source_item = span.text_item,
            .source_string = span.text_string,
            .byte_offset = span.start_byte,
            .byte_count = span.end_byte - span.start_byte,
            .has_codepoint_count = span.has_codepoint_count,
            .codepoint_count = span.codepoint_count,
            .is_ascii = span.text_string.is_ascii},
        item_out);
}

typedef struct lex_rule_value_request {
    const sxml_lex_compiled_rule *rule;
    lex_slice_span span;
} lex_rule_value_request;

static sxml_status lex_make_rule_value(sxml_item_heap *item_heap,
                                       const lex_rule_value_request *request,
                                       sxml_item *item_out) {
    if (request->rule->has_emit) {
        return lex_make_string_item(
            item_heap,
            (sxml_byte_view){.bytes = request->rule->emit_bytes,
                             .byte_count = request->rule->emit_length},
            item_out);
    }
    return lex_make_text_slice(item_heap, request->span, item_out);
}

typedef struct lex_xml_names {
    sxml_name_identifier tokens_name;
    sxml_name_identifier token_name;
    sxml_name_identifier kind_name;
    sxml_name_identifier offset_name;
    sxml_name_identifier line_name;
    sxml_name_identifier column_name;
} lex_xml_names;

static sxml_status lex_intern_xml_names(sxml_name_pool *name_pool,
                                        lex_xml_names *names) {
    const sxml_namespace_uri_identifier no_namespace = {
        .index = SXML_NAMESPACE_NONE};
    sxml_status status = sxml_name_pool_intern_name(
        name_pool,
        &(sxml_name_request){.namespace_uri = no_namespace,
                             .local_name = SXML_BYTE_VIEW_FROM_LITERAL("tokens")},
        &names->tokens_name);
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_name(
            name_pool,
            &(sxml_name_request){
                .namespace_uri = no_namespace,
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("token")},
            &names->token_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_name(
            name_pool,
            &(sxml_name_request){
                .namespace_uri = no_namespace,
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("kind")},
            &names->kind_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_name(
            name_pool,
            &(sxml_name_request){
                .namespace_uri = no_namespace,
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("offset")},
            &names->offset_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_name(
            name_pool,
            &(sxml_name_request){
                .namespace_uri = no_namespace,
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("line")},
            &names->line_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_intern_name(
            name_pool,
            &(sxml_name_request){
                .namespace_uri = no_namespace,
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("column")},
            &names->column_name);
    }
    return status;
}

static sxml_status lex_emit_integer_attribute(sxml_tree_builder builder,
                                              sxml_name_identifier name,
                                              uint64_t integer_value) {
    char digits[32];
    const int length =
        snprintf(digits, sizeof(digits), "%llu",
                 (unsigned long long)integer_value);
    if (length < 0) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return builder.operations->add_attribute(
        builder.state,
        &(sxml_attribute_event){
            .attribute_name = name,
            .attribute_value = {.bytes = (const uint8_t *)digits,
                                .byte_count = (size_t)length},
            .type_annotation = {.index = SXML_TYPE_NONE}});
}

/* ------------------------------------------- tokenize implementation */

typedef struct lex_kind_cache {
    sxml_allocator allocator;
    size_t *mode_offsets;
    sxml_item *kind_items;
    size_t total_rules;
} lex_kind_cache;

static sxml_status lex_kind_cache_build(const sxml_compiled_lexer *lexer,
                                        sxml_item_heap *item_heap,
                                        lex_kind_cache *cache) {
    *cache = (lex_kind_cache){.allocator = sxml_item_heap_as_allocator(item_heap)};
    size_t total_rules = 0;
    for (size_t mode_index = 0; mode_index < lexer->mode_count;
         mode_index += 1U) {
        total_rules += lexer->modes[mode_index].rule_count;
    }
    void *offsets_memory = NULL;
    void *items_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        cache->allocator,
        (sxml_allocation_request){
            .byte_count = lexer->mode_count * sizeof(size_t),
            .alignment = alignof(size_t)},
        &offsets_memory);
    if (status == SXML_STATUS_OK && total_rules > 0) {
        status = sxml_allocator_allocate(
            cache->allocator,
            (sxml_allocation_request){
                .byte_count = total_rules * sizeof(sxml_item),
                .alignment = alignof(sxml_item)},
            &items_memory);
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(cache->allocator, offsets_memory);
        sxml_allocator_release(cache->allocator, items_memory);
        return status;
    }
    cache->mode_offsets = offsets_memory;
    cache->kind_items = items_memory;
    size_t cursor = 0;
    for (size_t mode_index = 0; mode_index < lexer->mode_count;
         mode_index += 1U) {
        cache->mode_offsets[mode_index] = cursor;
        const sxml_lex_compiled_mode *mode = &lexer->modes[mode_index];
        for (size_t rule_index = 0; rule_index < mode->rule_count && cursor < total_rules;
             rule_index += 1U) {
            const sxml_lex_compiled_rule *rule = &mode->rules[rule_index];
            status = lex_make_string_item(
                item_heap,
                (sxml_byte_view){.bytes = rule->kind_bytes,
                                 .byte_count = rule->kind_length},
                &cache->kind_items[cursor]);
            if (status != SXML_STATUS_OK) {
                cache->total_rules = cursor;
                return status;
            }
            cursor += 1U;
        }
    }
    cache->total_rules = cursor;
    return SXML_STATUS_OK;
}

static void lex_kind_cache_release(lex_kind_cache *cache) {
    if (cache->kind_items != NULL) {
        for (size_t index = 0; index < cache->total_rules; index += 1U) {
            sxml_item_release(cache->kind_items[index]);
        }
        sxml_allocator_release(cache->allocator, cache->kind_items);
    }
    sxml_allocator_release(cache->allocator, cache->mode_offsets);
    memset(cache, 0, sizeof(*cache));
}

static sxml_status lex_execute_tokenize_xml(
    const sxml_function_call *call, const lex_tokenize_request *request,
    sxml_sequence *result) {
    const sxml_evaluation_environment *environment =
        call->dynamic_context == NULL
            ? NULL
            : sxml_processor_get_evaluation_environment(call->dynamic_context);
    if (environment == NULL || environment->processor == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = environment->processor;
    const sxml_allocator allocator = processor->allocator;
    lex_xml_names names = {0};
    sxml_status status = lex_intern_xml_names(processor->name_pool, &names);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_arena_tree *arena_tree = NULL;
    status = sxml_arena_tree_create(
        allocator,
        &(sxml_arena_tree_configuration){
            .allocator = allocator,
            .item_heap = processor->item_heap,
            .maximum_node_count = processor->limits.maximum_tree_node_count,
            .maximum_depth = processor->limits.xml_limits.maximum_depth,
            .maximum_text_byte_count =
                processor->limits.maximum_tree_text_byte_count,
            .keeps_locations = false,
            .duplicate_attribute_policy = SXML_DUPLICATE_ATTRIBUTE_POLICY_REJECT,
            .is_destroyed_when_unreferenced = true},
        &arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    const sxml_tree_builder builder = sxml_arena_tree_as_tree_builder(arena_tree);
    lex_cursor cursor;
    status = lex_cursor_initialize(
        lex_call_allocator(call),
        &(lex_cursor_init){
            .lexer = request->lexer,
            .text_item = request->text_item,
            .text_string = request->text_string,
            .start_codepoint = request->start_codepoint,
            .initial_modes = request->initial_modes,
            .tracks_positions = request->includes_positions},
        &cursor);
    if (status != SXML_STATUS_OK) {
        sxml_arena_tree_destroy(arena_tree);
        return status;
    }

    status = builder.operations->start_document(
        builder.state, &(sxml_document_start_event){0});
    if (status == SXML_STATUS_OK) {
        status = builder.operations->start_element(
            builder.state,
            &(sxml_element_start_event){
                .element_name = names.tokens_name,
                .type_annotation = {.index = SXML_TYPE_NONE}});
    }

    while (status == SXML_STATUS_OK) {
        lex_step_token token;
        status = lex_cursor_step(call, &cursor, &token);
        if (status != SXML_STATUS_OK || !token.has_token) {
            break;
        }
        const sxml_lex_compiled_rule *rule = token.rule;
        if (!rule->skip) {
            status = builder.operations->start_element(
                builder.state,
                &(sxml_element_start_event){
                    .element_name = names.token_name,
                    .type_annotation = {.index = SXML_TYPE_NONE}});
            if (status == SXML_STATUS_OK) {
                status = builder.operations->add_attribute(
                    builder.state,
                    &(sxml_attribute_event){
                        .attribute_name = names.kind_name,
                        .attribute_value = {.bytes = rule->kind_bytes,
                                            .byte_count = rule->kind_length},
                        .type_annotation = {.index = SXML_TYPE_NONE}});
            }
            if (status == SXML_STATUS_OK && request->includes_positions) {
                status = lex_emit_integer_attribute(builder, names.offset_name,
                                                    token.start_codepoint);
                if (status == SXML_STATUS_OK) {
                    status = lex_emit_integer_attribute(
                        builder, names.line_name, token.start_position.line);
                }
                if (status == SXML_STATUS_OK) {
                    status = lex_emit_integer_attribute(
                        builder, names.column_name,
                        token.start_position.column);
                }
            }
            const sxml_byte_view emitted_text =
                rule->has_emit
                    ? (sxml_byte_view){.bytes = rule->emit_bytes,
                                       .byte_count = rule->emit_length}
                    : (sxml_byte_view){
                          .bytes = cursor.utf8.bytes + token.start_byte,
                          .byte_count = token.end_byte - token.start_byte};
            if (status == SXML_STATUS_OK && emitted_text.byte_count > 0) {
                status = builder.operations->add_text(
                    builder.state, &(sxml_text_event){.text = emitted_text});
            }
            if (status == SXML_STATUS_OK) {
                status = builder.operations->end_element(builder.state);
            }
        }
        if (status == SXML_STATUS_OK && request->has_stop_kind &&
            lex_bytes_equal(
                (sxml_byte_view){.bytes = rule->kind_bytes,
                                 .byte_count = rule->kind_length},
                request->stop_kind)) {
            break;
        }
    }

    lex_cursor_release(&cursor);
    if (status == SXML_STATUS_OK) {
        status = builder.operations->end_element(builder.state);
    }
    if (status == SXML_STATUS_OK) {
        status = builder.operations->end_document(builder.state);
    }
    sxml_tree *finished = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_finish(arena_tree, &finished);
    }
    if (status != SXML_STATUS_OK) {
        sxml_arena_tree_destroy(arena_tree);
        return status;
    }
    const sxml_item document_node = sxml_node_item_make((sxml_node_reference){
        .tree = finished, .node_index = {.index = 0}, .namespace_number = 0});
    sxml_tree_release(finished);
    *result = sxml_sequence_from_item(document_node);
    return SXML_STATUS_OK;
}

static sxml_status lex_execute_tokenize(const sxml_function_call *call,
                                        const lex_tokenize_request *request,
                                        sxml_sequence *result) {
    if (request->outputs_xml) {
        return lex_execute_tokenize_xml(call, request, result);
    }

    sxml_type_identifier record_type = {.index = SXML_TYPE_NONE};
    sxml_status status =
        request->includes_positions
            ? lex_positioned_token_record_type(call->item_heap, &record_type)
            : lex_token_record_type(call->item_heap, &record_type);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    lex_kind_cache kind_cache = {0};
    status = lex_kind_cache_build(request->lexer, call->item_heap, &kind_cache);
    if (status != SXML_STATUS_OK) {
        lex_kind_cache_release(&kind_cache);
        return status;
    }

    const sxml_allocator allocator = lex_call_allocator(call);
    sxml_sequence_builder *builder = NULL;
    status = sxml_sequence_builder_create(
        allocator,
        &(sxml_sequence_builder_configuration){.item_heap = call->item_heap},
        &builder);
    if (status != SXML_STATUS_OK) {
        lex_kind_cache_release(&kind_cache);
        return status;
    }

    lex_cursor cursor;
    status = lex_cursor_initialize(
        allocator,
        &(lex_cursor_init){
            .lexer = request->lexer,
            .text_item = request->text_item,
            .text_string = request->text_string,
            .start_codepoint = request->start_codepoint,
            .initial_modes = request->initial_modes,
            .tracks_positions = request->includes_positions},
        &cursor);
    if (status != SXML_STATUS_OK) {
        sxml_sequence_builder_destroy(builder);
        lex_kind_cache_release(&kind_cache);
        return status;
    }

    while (status == SXML_STATUS_OK) {
        lex_step_token token;
        status = lex_cursor_step(call, &cursor, &token);
        if (status != SXML_STATUS_OK || !token.has_token) {
            break;
        }
        const sxml_lex_compiled_rule *rule = token.rule;
        if (!rule->skip) {
            sxml_item value_item = {0};
            status = lex_make_rule_value(
                call->item_heap,
                &(lex_rule_value_request){
                    .rule = rule,
                    .span = {.text_item = request->text_item,
                             .text_string = request->text_string,
                             .start_byte = token.start_byte,
                             .end_byte = token.end_byte,
                             .has_codepoint_count = true,
                             .codepoint_count = token.codepoint_count}},
                &value_item);
            if (status == SXML_STATUS_OK) {
                const sxml_item kind_item =
                    kind_cache.kind_items[kind_cache.mode_offsets[token.mode_index] +
                                          token.rule_index];
                sxml_sequence fields[5];
                fields[0] = sxml_sequence_from_item(kind_item);
                fields[1] = sxml_sequence_from_item(value_item);
                size_t field_count = 2U;
                if (request->includes_positions) {
                    fields[2] = sxml_sequence_from_item(
                        sxml_atomic_item_from_integer(
                            (int64_t)token.start_codepoint));
                    fields[3] = sxml_sequence_from_item(
                        sxml_atomic_item_from_integer(
                            (int64_t)token.start_position.line));
                    fields[4] = sxml_sequence_from_item(
                        sxml_atomic_item_from_integer(
                            (int64_t)token.start_position.column));
                    field_count = 5U;
                }
                sxml_item record_item = {0};
                status = sxml_record_make(
                    call->item_heap,
                    &(sxml_record_request){
                        .record_type = record_type,
                        .field_values = {.sequences = fields,
                                         .sequence_count = field_count}},
                    &record_item);
                sxml_item_release(value_item);
                if (status == SXML_STATUS_OK) {
                    status = sxml_sequence_builder_append_item(builder,
                                                               record_item);
                    sxml_item_release(record_item);
                }
            }
        }
        if (status == SXML_STATUS_OK && request->has_stop_kind &&
            lex_bytes_equal(
                (sxml_byte_view){.bytes = rule->kind_bytes,
                                 .byte_count = rule->kind_length},
                request->stop_kind)) {
            break;
        }
    }

    lex_cursor_release(&cursor);
    lex_kind_cache_release(&kind_cache);
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_builder_finish(builder, result);
    }
    sxml_sequence_builder_destroy(builder);
    return status;
}

/* ------------------------------------------- next implementation */

static sxml_status lex_execute_next(const sxml_function_call *call,
                                    const lex_next_request *request,
                                    sxml_sequence *result) {
    lex_cursor cursor;
    sxml_status status = lex_cursor_initialize(
        lex_call_allocator(call),
        &(lex_cursor_init){
            .lexer = request->lexer,
            .text_item = request->text_item,
            .text_string = request->text_string,
            .start_codepoint = request->start_codepoint,
            .initial_modes = request->initial_modes,
            .tracks_positions = false},
        &cursor);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    lex_step_token token = {0};
    while (status == SXML_STATUS_OK) {
        status = lex_cursor_step(call, &cursor, &token);
        if (status != SXML_STATUS_OK || !token.has_token || !token.rule->skip) {
            break;
        }
    }
    if (status != SXML_STATUS_OK || !token.has_token) {
        lex_cursor_release(&cursor);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_empty();
        }
        return status;
    }

    sxml_type_identifier record_type = {.index = SXML_TYPE_NONE};
    status = lex_next_record_type(call->item_heap, &record_type);
    sxml_item kind_item = {0};
    sxml_item value_item = {0};
    sxml_item mode_item = {0};
    sxml_item stack_item = {0};
    if (status == SXML_STATUS_OK) {
        status = lex_make_string_item(
            call->item_heap,
            (sxml_byte_view){.bytes = token.rule->kind_bytes,
                             .byte_count = token.rule->kind_length},
            &kind_item);
    }
    if (status == SXML_STATUS_OK) {
        status = lex_make_rule_value(
            call->item_heap,
            &(lex_rule_value_request){
                .rule = token.rule,
                .span = {.text_item = request->text_item,
                         .text_string = request->text_string,
                         .start_byte = token.start_byte,
                         .end_byte = token.end_byte,
                         .has_codepoint_count = true,
                         .codepoint_count = token.codepoint_count}},
            &value_item);
    }
    if (status == SXML_STATUS_OK) {
        const uint32_t next_mode = lex_mode_stack_current(&cursor.mode_stack);
        const sxml_lex_compiled_mode *target_mode =
            &request->lexer->modes[next_mode];
        status = lex_make_string_item(
            call->item_heap,
            (sxml_byte_view){.bytes = target_mode->name_bytes,
                             .byte_count = target_mode->name_length},
            &mode_item);
    }
    if (status == SXML_STATUS_OK) {
        status = lex_mode_stack_make_array(
            call->item_heap,
            (lex_mode_stack_export){.lexer = request->lexer,
                                    .stack = &cursor.mode_stack},
            &stack_item);
    }
    if (status == SXML_STATUS_OK) {
        sxml_sequence fields[6] = {
            sxml_sequence_from_item(kind_item),
            sxml_sequence_from_item(value_item),
            sxml_sequence_from_item(
                sxml_atomic_item_from_integer((int64_t)token.start_codepoint)),
            sxml_sequence_from_item(
                sxml_atomic_item_from_integer((int64_t)cursor.codepoint_offset)),
            sxml_sequence_from_item(mode_item),
            sxml_sequence_from_item(stack_item),
        };
        sxml_item record_item = {0};
        status = sxml_record_make(
            call->item_heap,
            &(sxml_record_request){
                .record_type = record_type,
                .field_values = {.sequences = fields, .sequence_count = 6U}},
            &record_item);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(record_item);
        }
    }
    sxml_item_release(kind_item);
    sxml_item_release(value_item);
    sxml_item_release(mode_item);
    sxml_item_release(stack_item);
    lex_cursor_release(&cursor);
    return status;
}

/* ------------------------------------------- scan-until implementation */

typedef enum lex_trigger_kind {
    SXML_LEX_TRIGGER_NONE = 0,
    SXML_LEX_TRIGGER_ALWAYS,
    SXML_LEX_TRIGGER_MAP,
} lex_trigger_kind;

typedef struct lex_rule_trigger {
    lex_trigger_kind kind;
    /* Borrowed from triggers_map when kind == LEX_TRIGGER_MAP. */
    sxml_item value_map;
} lex_rule_trigger;

typedef struct lex_trigger_table {
    sxml_allocator allocator;
    size_t *mode_offsets;
    lex_rule_trigger *entries;
} lex_trigger_table;

static void lex_trigger_table_release(lex_trigger_table *table) {
    sxml_allocator_release(table->allocator, table->mode_offsets);
    sxml_allocator_release(table->allocator, table->entries);
    memset(table, 0, sizeof(*table));
}

static sxml_status lex_trigger_table_build(const sxml_function_call *call,
                                           const lex_scan_until_request *request,
                                           lex_trigger_table *table) {
    const sxml_compiled_lexer *lexer = request->lexer;
    *table = (lex_trigger_table){.allocator = lex_call_allocator(call)};
    size_t total_rules = 0;
    for (size_t mode_index = 0; mode_index < lexer->mode_count;
         mode_index += 1U) {
        total_rules += lexer->modes[mode_index].rule_count;
    }
    void *offsets_memory = NULL;
    void *entries_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        table->allocator,
        (sxml_allocation_request){
            .byte_count = lexer->mode_count * sizeof(size_t),
            .alignment = alignof(size_t)},
        &offsets_memory);
    if (status == SXML_STATUS_OK && total_rules > 0) {
        status = sxml_allocator_allocate(
            table->allocator,
            (sxml_allocation_request){
                .byte_count = total_rules * sizeof(lex_rule_trigger),
                .alignment = alignof(lex_rule_trigger)},
            &entries_memory);
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(table->allocator, offsets_memory);
        sxml_allocator_release(table->allocator, entries_memory);
        return status;
    }
    table->mode_offsets = offsets_memory;
    table->entries = entries_memory;

    size_t cursor = 0;
    for (size_t mode_index = 0; mode_index < lexer->mode_count;
         mode_index += 1U) {
        table->mode_offsets[mode_index] = cursor;
        const sxml_lex_compiled_mode *mode = &lexer->modes[mode_index];
        for (size_t rule_index = 0; rule_index < mode->rule_count && cursor < total_rules;
             rule_index += 1U) {
            const sxml_lex_compiled_rule *rule = &mode->rules[rule_index];
            table->entries[cursor] = (lex_rule_trigger){.kind = SXML_LEX_TRIGGER_NONE};
            sxml_item key_item = {0};
            status = lex_make_string_item(
                call->item_heap,
                (sxml_byte_view){.bytes = rule->kind_bytes,
                                 .byte_count = rule->kind_length},
                &key_item);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            sxml_map_lookup lookup = {0};
            status = sxml_map_find(request->triggers_map, key_item, &lookup);
            sxml_item_release(key_item);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (lookup.is_found) {
                lex_single_item_result value_item = {0};
                status = lex_read_single_item(call, lookup.entry.value,
                                              &value_item);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                if (!value_item.is_present || value_item.is_multiple) {
                    return lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Each trigger value must be xs:boolean or "
                                "map(*)")});
                }
                lex_boolean_value boolean_flag = {0};
                if (lex_item_as_boolean(value_item.item, &boolean_flag)) {
                    if (boolean_flag.flag) {
                        table->entries[cursor].kind = SXML_LEX_TRIGGER_ALWAYS;
                    }
                } else if (sxml_item_get_kind(value_item.item) ==
                           SXML_ITEM_KIND_MAP) {
                    table->entries[cursor].kind = SXML_LEX_TRIGGER_MAP;
                    table->entries[cursor].value_map = value_item.item;
                } else {
                    return lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Each trigger value must be xs:boolean or "
                                "map(*)")});
                }
            }
            cursor += 1U;
        }
    }
    return SXML_STATUS_OK;
}

typedef struct lex_byte_accumulator {
    sxml_allocator allocator;
    uint8_t *bytes;
    size_t byte_count;
    size_t capacity;
    bool is_ascii;
} lex_byte_accumulator;

static void lex_byte_accumulator_release(lex_byte_accumulator *accumulator) {
    sxml_allocator_release(accumulator->allocator, accumulator->bytes);
    accumulator->bytes = NULL;
    accumulator->byte_count = 0;
    accumulator->capacity = 0;
}

static sxml_status lex_byte_accumulator_append(lex_byte_accumulator *accumulator,
                                               sxml_byte_view chunk) {
    if (chunk.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    if (accumulator->byte_count + chunk.byte_count > accumulator->capacity) {
        size_t new_capacity =
            accumulator->capacity == 0 ? 256U : accumulator->capacity * 2U;
        while (new_capacity < accumulator->byte_count + chunk.byte_count) {
            new_capacity *= 2U;
        }
        void *memory = NULL;
        const sxml_status status = sxml_allocator_allocate(
            accumulator->allocator,
            (sxml_allocation_request){.byte_count = new_capacity,
                                      .alignment = alignof(uint8_t)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (accumulator->byte_count > 0) {
            memcpy(memory, accumulator->bytes, accumulator->byte_count);
        }
        sxml_allocator_release(accumulator->allocator, accumulator->bytes);
        accumulator->bytes = memory;
        accumulator->capacity = new_capacity;
    }
    memcpy(accumulator->bytes + accumulator->byte_count, chunk.bytes,
           chunk.byte_count);
    accumulator->byte_count += chunk.byte_count;
    if (accumulator->is_ascii) {
        for (size_t index = 0; index < chunk.byte_count; index += 1U) {
            if (chunk.bytes[index] >= 0x80U) {
                accumulator->is_ascii = false;
                break;
            }
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status lex_execute_scan_until(const sxml_function_call *call,
                                          const lex_scan_until_request *request,
                                          sxml_sequence *result) {
    sxml_type_identifier result_record_type = {.index = SXML_TYPE_NONE};
    sxml_type_identifier token_record_type = {.index = SXML_TYPE_NONE};
    sxml_status status =
        lex_scan_until_record_type(call->item_heap, &result_record_type);
    if (status == SXML_STATUS_OK) {
        status =
            lex_trigger_token_record_type(call->item_heap, &token_record_type);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }

    lex_trigger_table triggers = {0};
    status = lex_trigger_table_build(call, request, &triggers);
    if (status != SXML_STATUS_OK) {
        lex_trigger_table_release(&triggers);
        return status;
    }

    const sxml_allocator allocator = lex_call_allocator(call);
    lex_cursor cursor;
    status = lex_cursor_initialize(
        allocator,
        &(lex_cursor_init){
            .lexer = request->lexer,
            .text_item = request->text_item,
            .text_string = request->text_string,
            .start_codepoint = request->start_codepoint,
            .initial_modes = request->initial_modes,
            .tracks_positions = false},
        &cursor);
    if (status != SXML_STATUS_OK) {
        lex_trigger_table_release(&triggers);
        return status;
    }
    lex_byte_accumulator buffer = {.allocator = allocator, .is_ascii = true};

    const sxml_byte_view utf8 = cursor.utf8;
    const size_t start_byte = cursor.start_byte;
    size_t contiguous_start = start_byte;
    bool used_buffer = false;
    lex_step_token trigger_token = {0};

    while (status == SXML_STATUS_OK) {
        lex_step_token token;
        status = lex_cursor_step(call, &cursor, &token);
        if (status != SXML_STATUS_OK || !token.has_token) {
            break;
        }
        const sxml_lex_compiled_rule *rule = token.rule;
        const lex_rule_trigger rule_trigger =
            triggers.entries[triggers.mode_offsets[token.mode_index] +
                             token.rule_index];
        bool is_triggered = false;
        if (rule_trigger.kind == SXML_LEX_TRIGGER_ALWAYS) {
            is_triggered = true;
        } else if (rule_trigger.kind == SXML_LEX_TRIGGER_MAP) {
            const sxml_byte_view probe_bytes =
                rule->has_emit
                    ? (sxml_byte_view){.bytes = rule->emit_bytes,
                                       .byte_count = rule->emit_length}
                    : (sxml_byte_view){
                          .bytes = utf8.bytes + token.start_byte,
                          .byte_count = token.end_byte - token.start_byte};
            sxml_map_string_lookup lookup = {.is_found = false};
            status = sxml_map_has_string_key(rule_trigger.value_map,
                                             probe_bytes, &lookup);
            if (status != SXML_STATUS_OK) {
                break;
            }
            is_triggered = lookup.is_found;
        }

        if (is_triggered) {
            trigger_token = token;
            break;
        }

        if (request->collects_passthrough && (rule->skip || rule->has_emit)) {
            used_buffer = true;
            if (token.start_byte > contiguous_start) {
                status = lex_byte_accumulator_append(
                    &buffer,
                    (sxml_byte_view){
                        .bytes = utf8.bytes + contiguous_start,
                        .byte_count = token.start_byte - contiguous_start});
            }
            if (status == SXML_STATUS_OK && !rule->skip && rule->has_emit) {
                status = lex_byte_accumulator_append(
                    &buffer, (sxml_byte_view){.bytes = rule->emit_bytes,
                                              .byte_count = rule->emit_length});
            }
            contiguous_start = token.end_byte;
        }
    }

    sxml_item passthrough_item = {0};
    sxml_item token_item = {0};
    sxml_item mode_item = {0};
    sxml_item stack_item = {0};
    const bool found_trigger = trigger_token.has_token;
    const size_t passthrough_end_byte =
        found_trigger ? trigger_token.start_byte : utf8.byte_count;

    if (status == SXML_STATUS_OK) {
        if (!request->collects_passthrough ||
            (!used_buffer && passthrough_end_byte <= start_byte)) {
            status = lex_make_string_item(
                call->item_heap,
                (sxml_byte_view){.bytes = NULL, .byte_count = 0},
                &passthrough_item);
        } else if (!used_buffer) {
            const size_t passthrough_end_cp =
                found_trigger ? trigger_token.start_codepoint
                              : cursor.codepoint_offset;
            status = lex_make_text_slice(
                call->item_heap,
                (lex_slice_span){
                    .text_item = request->text_item,
                    .text_string = request->text_string,
                    .start_byte = start_byte,
                    .end_byte = passthrough_end_byte,
                    .has_codepoint_count = true,
                    .codepoint_count =
                        passthrough_end_cp - request->start_codepoint},
                &passthrough_item);
        } else {
            if (passthrough_end_byte > contiguous_start) {
                status = lex_byte_accumulator_append(
                    &buffer,
                    (sxml_byte_view){
                        .bytes = utf8.bytes + contiguous_start,
                        .byte_count = passthrough_end_byte - contiguous_start});
            }
            if (status == SXML_STATUS_OK) {
                const sxml_byte_view view = {.bytes = buffer.bytes,
                                             .byte_count = buffer.byte_count};
                const size_t codepoint_count =
                    buffer.is_ascii ? buffer.byte_count
                                    : lex_count_codepoints(view);
                status = sxml_atomic_item_make_validated_string(
                    call->item_heap,
                    (sxml_string){.utf8 = view,
                                  .codepoint_count = codepoint_count,
                                  .is_ascii = buffer.is_ascii},
                    &passthrough_item);
            }
        }
    }

    if (status == SXML_STATUS_OK && found_trigger) {
        sxml_item kind_item = {0};
        sxml_item value_item = {0};
        status = lex_make_string_item(
            call->item_heap,
            (sxml_byte_view){.bytes = trigger_token.rule->kind_bytes,
                             .byte_count = trigger_token.rule->kind_length},
            &kind_item);
        if (status == SXML_STATUS_OK) {
            status = lex_make_rule_value(
                call->item_heap,
                &(lex_rule_value_request){
                    .rule = trigger_token.rule,
                    .span = {.text_item = request->text_item,
                             .text_string = request->text_string,
                             .start_byte = trigger_token.start_byte,
                             .end_byte = trigger_token.end_byte,
                             .has_codepoint_count = true,
                             .codepoint_count = trigger_token.codepoint_count}},
                &value_item);
        }
        if (status == SXML_STATUS_OK) {
            const size_t trigger_end_cp =
                trigger_token.start_codepoint + trigger_token.codepoint_count;
            sxml_sequence token_fields[4] = {
                sxml_sequence_from_item(kind_item),
                sxml_sequence_from_item(value_item),
                sxml_sequence_from_item(sxml_atomic_item_from_integer(
                    (int64_t)trigger_token.start_codepoint)),
                sxml_sequence_from_item(
                    sxml_atomic_item_from_integer((int64_t)trigger_end_cp)),
            };
            status = sxml_record_make(
                call->item_heap,
                &(sxml_record_request){
                    .record_type = token_record_type,
                    .field_values = {.sequences = token_fields,
                                     .sequence_count = 4U}},
                &token_item);
        }
        sxml_item_release(kind_item);
        sxml_item_release(value_item);
    }

    if (status == SXML_STATUS_OK) {
        const uint32_t active_mode = lex_mode_stack_current(&cursor.mode_stack);
        const sxml_lex_compiled_mode *mode =
            &request->lexer->modes[active_mode];
        status = lex_make_string_item(
            call->item_heap,
            (sxml_byte_view){.bytes = mode->name_bytes,
                             .byte_count = mode->name_length},
            &mode_item);
    }

    if (status == SXML_STATUS_OK) {
        status = lex_mode_stack_make_array(
            call->item_heap,
            (lex_mode_stack_export){.lexer = request->lexer,
                                    .stack = &cursor.mode_stack},
            &stack_item);
    }

    if (status == SXML_STATUS_OK) {
        sxml_sequence result_fields[5] = {
            sxml_sequence_from_item(passthrough_item),
            found_trigger ? sxml_sequence_from_item(token_item)
                          : sxml_sequence_empty(),
            sxml_sequence_from_item(
                sxml_atomic_item_from_integer((int64_t)cursor.codepoint_offset)),
            sxml_sequence_from_item(mode_item),
            sxml_sequence_from_item(stack_item),
        };
        sxml_item record_item = {0};
        status = sxml_record_make(
            call->item_heap,
            &(sxml_record_request){
                .record_type = result_record_type,
                .field_values = {.sequences = result_fields,
                                 .sequence_count = 5U}},
            &record_item);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(record_item);
        }
    }

    sxml_item_release(passthrough_item);
    sxml_item_release(token_item);
    sxml_item_release(mode_item);
    sxml_item_release(stack_item);
    lex_byte_accumulator_release(&buffer);
    lex_cursor_release(&cursor);
    lex_trigger_table_release(&triggers);
    return status;
}

/* ------------------------------------------- Spec parsing & lex:compile */

static sxml_status lex_parse_rule_map(const sxml_function_call *call,
                                      sxml_item rule_map,
                                      sxml_lex_rule_spec *rule_out) {
    *rule_out = (sxml_lex_rule_spec){0};
    if (sxml_item_get_kind(rule_map) != SXML_ITEM_KIND_MAP) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Each lexer rule must be a map")});
    }
    size_t entry_count = 0;
    sxml_status status = sxml_map_get_size(rule_map, &entry_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    bool has_kind = false;
    bool has_pattern = false;
    size_t transition_count = 0;

    for (size_t index = 0; index < entry_count; index += 1U) {
        sxml_map_entry entry = {0};
        status = sxml_map_get_entry(rule_map, index, &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_byte_view key = {0};
        if (!lex_item_as_string_bytes(entry.key, &key)) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Lexer rule keys must be strings")});
        }
        lex_single_item_result value = {0};
        status = lex_read_single_item(call, entry.value, &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!value.is_present || value.is_multiple) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Lexer rule field values must be single items")});
        }

        if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("kind"))) {
            if (!lex_item_as_string_bytes(value.item, &rule_out->kind) ||
                rule_out->kind.byte_count == 0) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'kind' must be a non-empty string")});
            }
            has_kind = true;
        } else if (lex_bytes_equal(key,
                                   SXML_BYTE_VIEW_FROM_LITERAL("pattern"))) {
            if (!lex_item_as_string_bytes(value.item, &rule_out->pattern) ||
                rule_out->pattern.byte_count == 0) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'pattern' must be a non-empty string")});
            }
            has_pattern = true;
        } else if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("skip"))) {
            lex_boolean_value parsed = {0};
            if (!lex_item_as_boolean(value.item, &parsed)) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'skip' must be xs:boolean")});
            }
            rule_out->skip = parsed.flag;
        } else if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("emit"))) {
            if (!lex_item_as_string_bytes(value.item, &rule_out->emit)) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'emit' must be xs:string")});
            }
            rule_out->has_emit = true;
        } else if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("bol"))) {
            lex_boolean_value parsed = {0};
            if (!lex_item_as_boolean(value.item, &parsed)) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'bol' must be xs:boolean")});
            }
            rule_out->at_beginning_of_line = parsed.flag;
        } else if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("goto"))) {
            if (!lex_item_as_string_bytes(value.item,
                                          &rule_out->target_mode_name) ||
                rule_out->target_mode_name.byte_count == 0) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'goto' must be a non-empty mode name")});
            }
            rule_out->action = SXML_LEX_MODE_ACTION_GOTO;
            transition_count += 1U;
        } else if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("push"))) {
            if (!lex_item_as_string_bytes(value.item,
                                          &rule_out->target_mode_name) ||
                rule_out->target_mode_name.byte_count == 0) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'push' must be a non-empty mode name")});
            }
            rule_out->action = SXML_LEX_MODE_ACTION_PUSH;
            transition_count += 1U;
        } else if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("pop"))) {
            lex_boolean_value pops = {0};
            if (!lex_item_as_boolean(value.item, &pops)) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Rule 'pop' must be xs:boolean")});
            }
            if (pops.flag) {
                rule_out->action = SXML_LEX_MODE_ACTION_POP;
                transition_count += 1U;
            }
        } else {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Unknown field in lexer rule map")});
        }
    }

    if (!has_kind || !has_pattern || transition_count > 1U) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Each rule requires 'kind' and 'pattern' and at most one "
                    "mode transition")});
    }
    return SXML_STATUS_OK;
}

static sxml_status lex_parse_mode_rules(const sxml_function_call *call,
                                        sxml_item rules_array,
                                        sxml_lex_mode_spec *mode_out) {
    if (sxml_item_get_kind(rules_array) != SXML_ITEM_KIND_ARRAY) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Mode rules must be an array of rule maps")});
    }
    size_t rule_count = 0;
    sxml_status status = sxml_array_get_size(rules_array, &rule_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (rule_count == 0) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Each lexical mode must have at least one rule")});
    }
    void *rules_memory = NULL;
    status = sxml_allocator_allocate(
        lex_call_allocator(call),
        (sxml_allocation_request){
            .byte_count = rule_count * sizeof(sxml_lex_rule_spec),
            .alignment = alignof(sxml_lex_rule_spec)},
        &rules_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_lex_rule_spec *rules = rules_memory;
    for (size_t index = 0; index < rule_count; index += 1U) {
        sxml_sequence member = sxml_sequence_empty();
        status = sxml_array_get_member(rules_array, index, &member);
        if (status != SXML_STATUS_OK) {
            sxml_allocator_release(lex_call_allocator(call), rules);
            return status;
        }
        lex_single_item_result rule_item = {0};
        status = lex_read_single_item(call, member, &rule_item);
        if (status != SXML_STATUS_OK) {
            sxml_allocator_release(lex_call_allocator(call), rules);
            return status;
        }
        if (!rule_item.is_present || rule_item.is_multiple) {
            sxml_allocator_release(lex_call_allocator(call), rules);
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Each member of a mode's rules array must be a single "
                        "rule map")});
        }
        status = lex_parse_rule_map(call, rule_item.item, &rules[index]);
        if (status != SXML_STATUS_OK) {
            sxml_allocator_release(lex_call_allocator(call), rules);
            return status;
        }
    }
    mode_out->rules = rules;
    mode_out->rule_count = rule_count;
    return SXML_STATUS_OK;
}

typedef struct lex_bound_function_spec {
    const sxml_sequence_type *parameter_types;
    size_t parameter_count;
    sxml_sequence_type result_type;
    sxml_function_body body;
} lex_bound_function_spec;

static sxml_status lex_make_bound_function(const sxml_function_call *call,
                                           const lex_bound_function_spec *spec,
                                           sxml_item *function_out) {
    sxml_type_identifier signature = {.index = SXML_TYPE_NONE};
    sxml_status status = sxml_type_registry_register_item_type(
        sxml_item_heap_get_type_registry(call->item_heap),
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_FUNCTION,
            .variety_details =
                {.function_type =
                     {.is_any_function = false,
                      .parameter_types =
                          {.sequence_types = spec->parameter_types,
                           .sequence_type_count = spec->parameter_count},
                      .result_type = spec->result_type}}},
        &signature);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_function_item_make(
        call->item_heap,
        &(sxml_function_item_request){
            .function_name = {.index = 0},
            .signature = signature,
            .function_annotations = {.function_annotations = NULL,
                                     .function_annotation_count = 0},
            .captured_values = {.sequences = NULL, .sequence_count = 0},
            .body = spec->body},
        function_out);
}

static sxml_status lex_build_lexer_record(const sxml_function_call *call,
                                          sxml_compiled_lexer *lexer,
                                          sxml_sequence *result) {
    const sxml_sequence_type string_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type integer_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type map_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_MAP),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    const sxml_sequence_type optional_map_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_MAP),
        .occurrence = SXML_OCCURRENCE_ZERO_OR_ONE};
    const sxml_sequence_type any_items_type = {
        .item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
        .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE};

    const sxml_sequence_type tokenize_params[1] = {string_type};
    const sxml_sequence_type next_params[2] = {string_type, integer_type};
    const sxml_sequence_type scan_until_params[3] = {string_type, integer_type,
                                                     map_type};

    sxml_item tokenize_function = {0};
    sxml_item next_function = {0};
    sxml_item scan_until_function = {0};

    sxml_status status = lex_make_bound_function(
        call,
        &(lex_bound_function_spec){
            .parameter_types = tokenize_params,
            .parameter_count = 1U,
            .result_type = any_items_type,
            .body = {.state = lexer,
                     .operations = &lex_tokenize_body_operations}},
        &tokenize_function);
    if (status == SXML_STATUS_OK) {
        status = lex_make_bound_function(
            call,
            &(lex_bound_function_spec){
                .parameter_types = next_params,
                .parameter_count = 2U,
                .result_type = optional_map_type,
                .body = {.state = lexer,
                         .operations = &lex_next_body_operations}},
            &next_function);
    }
    if (status == SXML_STATUS_OK) {
        status = lex_make_bound_function(
            call,
            &(lex_bound_function_spec){
                .parameter_types = scan_until_params,
                .parameter_count = 3U,
                .result_type = map_type,
                .body = {.state = lexer,
                         .operations = &lex_scan_until_body_operations}},
            &scan_until_function);
    }

    sxml_type_identifier record_type = {.index = SXML_TYPE_NONE};
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type any_function_type = {
            .item_type = sxml_builtin_type_identifier(SXML_TYPE_FUNCTION),
            .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
        const sxml_record_field fields[3] = {
            {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("tokenize"),
             .field_type = any_function_type},
            {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("next"),
             .field_type = any_function_type},
            {.field_name = SXML_BYTE_VIEW_FROM_LITERAL("scan-until"),
             .field_type = any_function_type},
        };
        status = lex_register_record_type(
            call->item_heap,
            (sxml_record_field_view){.record_fields = fields,
                                     .record_field_count = 3U},
            &record_type);
    }
    if (status == SXML_STATUS_OK) {
        sxml_sequence values[3] = {
            sxml_sequence_from_item(tokenize_function),
            sxml_sequence_from_item(next_function),
            sxml_sequence_from_item(scan_until_function),
        };
        sxml_item record_item = {0};
        status = sxml_record_make(
            call->item_heap,
            &(sxml_record_request){
                .record_type = record_type,
                .field_values = {.sequences = values, .sequence_count = 3U}},
            &record_item);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(record_item);
        }
    }
    sxml_item_release(tokenize_function);
    sxml_item_release(next_function);
    sxml_item_release(scan_until_function);
    return status;
}

static sxml_status call_compile(const sxml_function_call *call,
                                sxml_sequence *result) {
    lex_single_item_result spec_argument = {0};
    sxml_status status =
        lex_read_single_item(call, lex_call_argument(call, 0), &spec_argument);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!spec_argument.is_present ||
        sxml_item_get_kind(spec_argument.item) != SXML_ITEM_KIND_MAP) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "lex:compile expects a specification map")});
    }

    size_t entry_count = 0;
    status = sxml_map_get_size(spec_argument.item, &entry_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    bool has_rules = false;
    bool has_modes = false;
    bool has_initial = false;
    sxml_item rules_item = {0};
    sxml_item modes_item = {0};
    sxml_byte_view initial_name = SXML_BYTE_VIEW_FROM_LITERAL("default");

    for (size_t index = 0; index < entry_count; index += 1U) {
        sxml_map_entry entry = {0};
        status = sxml_map_get_entry(spec_argument.item, index, &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_byte_view key = {0};
        if (!lex_item_as_string_bytes(entry.key, &key)) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Lexer specification keys must be strings")});
        }
        lex_single_item_result value = {0};
        status = lex_read_single_item(call, entry.value, &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!value.is_present || value.is_multiple) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Lexer specification values must be single items")});
        }
        if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("rules"))) {
            has_rules = true;
            rules_item = value.item;
        } else if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("modes"))) {
            has_modes = true;
            modes_item = value.item;
        } else if (lex_bytes_equal(key,
                                   SXML_BYTE_VIEW_FROM_LITERAL("initial"))) {
            if (!lex_item_as_string_bytes(value.item, &initial_name) ||
                initial_name.byte_count == 0) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Specification 'initial' must be a non-empty mode "
                            "name")});
            }
            has_initial = true;
        } else {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Unknown key in lexer specification")});
        }
    }

    if (has_rules == has_modes) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Lexer specification must define either 'rules' or "
                    "'modes', not both")});
    }

    const sxml_allocator allocator = lex_call_allocator(call);
    sxml_lex_mode_spec *modes = NULL;
    size_t mode_count = 0;

    if (has_rules) {
        if (has_initial &&
            !lex_bytes_equal(initial_name,
                             SXML_BYTE_VIEW_FROM_LITERAL("default"))) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("unknown-mode"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Single-mode 'rules' specification only defines the "
                        "'default' mode")});
        }
        void *modes_memory = NULL;
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){
                .byte_count = sizeof(sxml_lex_mode_spec),
                .alignment = alignof(sxml_lex_mode_spec)},
            &modes_memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        modes = modes_memory;
        mode_count = 1U;
        modes[0] = (sxml_lex_mode_spec){
            .name = SXML_BYTE_VIEW_FROM_LITERAL("default")};
        status = lex_parse_mode_rules(call, rules_item, &modes[0]);
    } else {
        if (sxml_item_get_kind(modes_item) != SXML_ITEM_KIND_MAP) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Specification 'modes' must be a map")});
        }
        status = sxml_map_get_size(modes_item, &mode_count);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (mode_count == 0) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Specification 'modes' must define at least one "
                        "mode")});
        }
        void *modes_memory = NULL;
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){
                .byte_count = mode_count * sizeof(sxml_lex_mode_spec),
                .alignment = alignof(sxml_lex_mode_spec)},
            &modes_memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        modes = modes_memory;
        memset(modes, 0, mode_count * sizeof(sxml_lex_mode_spec));
        for (size_t index = 0; status == SXML_STATUS_OK && index < mode_count;
             index += 1U) {
            sxml_map_entry entry = {0};
            status = sxml_map_get_entry(modes_item, index, &entry);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (!lex_item_as_string_bytes(entry.key, &modes[index].name) ||
                modes[index].name.byte_count == 0) {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Mode names must be non-empty strings")});
                break;
            }
            lex_single_item_result array_value = {0};
            status = lex_read_single_item(call, entry.value, &array_value);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (!array_value.is_present || array_value.is_multiple) {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Each mode must map to a single rules array")});
                break;
            }
            status = lex_parse_mode_rules(call, array_value.item, &modes[index]);
        }
    }

    sxml_lex_compile_result compiled = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_compiled_lexer_create(
            allocator,
            &(sxml_lex_compile_spec){.modes = modes,
                                     .mode_count = mode_count,
                                     .initial_mode_name = initial_name},
            &compiled);
        if (status != SXML_STATUS_OK &&
            compiled.lex_error != SXML_LEX_ERROR_NONE) {
            status = lex_report_compile_error(call, compiled.lex_error);
        }
    }
    if (modes != NULL) {
        for (size_t index = 0; index < mode_count; index += 1U) {
            sxml_allocator_release(allocator, (void *)modes[index].rules);
        }
        sxml_allocator_release(allocator, modes);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }

    status = lex_build_lexer_record(call, compiled.lexer, result);
    /* Each bound function item retains its own reference to compiled.lexer. */
    sxml_compiled_lexer_release(compiled.lexer);
    return status;
}

/* ------------------------------------------- Shared mode option parser */

typedef struct lex_mode_option_input {
    const sxml_compiled_lexer *lexer;
    sxml_byte_view key;
    sxml_sequence value;
} lex_mode_option_input;

typedef struct lex_mode_option_state {
    lex_mode_stack stack;
    bool has_mode;
    bool has_mode_stack;
    bool handled;
} lex_mode_option_state;

typedef struct lex_mode_push_context {
    const sxml_compiled_lexer *lexer;
    sxml_item item;
} lex_mode_push_context;

static sxml_status lex_push_mode_from_item(const sxml_function_call *call,
                                           lex_mode_push_context context,
                                           lex_mode_stack *stack) {
    sxml_byte_view mode_name = {0};
    if (!lex_item_as_string_bytes(context.item, &mode_name)) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Mode names in options must be strings")});
    }
    uint32_t mode_index = 0;
    if (!sxml_compiled_lexer_find_mode(context.lexer, mode_name, &mode_index)) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("unknown-mode"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Unknown lexical mode in options")});
    }
    return lex_mode_stack_push(stack, mode_index);
}

static sxml_status lex_parse_mode_option(const sxml_function_call *call,
                                         lex_mode_option_input input,
                                         lex_mode_option_state *state) {
    state->handled = false;
    if (lex_bytes_equal(input.key, SXML_BYTE_VIEW_FROM_LITERAL("mode"))) {
        state->handled = true;
        if (state->has_mode_stack) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Cannot specify both 'mode' and 'mode-stack'")});
        }
        lex_single_item_result value = {0};
        const sxml_status status = lex_read_single_item(call, input.value, &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!value.is_present) {
            return SXML_STATUS_OK;
        }
        if (value.is_multiple) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Option 'mode' must be a single string")});
        }
        state->stack.count = 0;
        const sxml_status push_status = lex_push_mode_from_item(
            call,
            (lex_mode_push_context){.lexer = input.lexer, .item = value.item},
            &state->stack);
        if (push_status == SXML_STATUS_OK) {
            state->has_mode = true;
        }
        return push_status;
    }

    if (!lex_bytes_equal(input.key,
                         SXML_BYTE_VIEW_FROM_LITERAL("mode-stack"))) {
        return SXML_STATUS_OK;
    }

    state->handled = true;
    if (state->has_mode) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Cannot specify both 'mode' and 'mode-stack'")});
    }

    state->stack.count = 0;
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(input.value);
    sxml_iteration_step first = {0};
    sxml_status status =
        sxml_sequence_iterator_next(&iterator, call->error_record, &first);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!first.has_item) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Option 'mode-stack' must be non-empty")});
    }

    if (sxml_item_get_kind(first.item) == SXML_ITEM_KIND_ARRAY) {
        sxml_iteration_step extra = {0};
        status =
            sxml_sequence_iterator_next(&iterator, call->error_record, &extra);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (extra.has_item) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Option 'mode-stack' must be a single array or "
                        "sequence of strings")});
        }
        size_t member_count = 0;
        status = sxml_array_get_size(first.item, &member_count);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (member_count == 0) {
            return lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "Option 'mode-stack' must be non-empty")});
        }
        for (size_t index = 0; index < member_count; index += 1U) {
            sxml_sequence member = sxml_sequence_empty();
            status = sxml_array_get_member(first.item, index, &member);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            lex_single_item_result entry = {0};
            status = lex_read_single_item(call, member, &entry);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (!entry.is_present || entry.is_multiple) {
                return lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Each entry in 'mode-stack' must be a single "
                            "mode name string")});
            }
            status = lex_push_mode_from_item(
                call,
                (lex_mode_push_context){.lexer = input.lexer,
                                        .item = entry.item},
                &state->stack);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        state->has_mode_stack = true;
        return SXML_STATUS_OK;
    }

    status = lex_push_mode_from_item(
        call,
        (lex_mode_push_context){.lexer = input.lexer, .item = first.item},
        &state->stack);
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step = {0};
        status =
            sxml_sequence_iterator_next(&iterator, call->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        status = lex_push_mode_from_item(
            call,
            (lex_mode_push_context){.lexer = input.lexer, .item = step.item},
            &state->stack);
    }
    if (status == SXML_STATUS_OK) {
        state->has_mode_stack = true;
    }
    return status;
}

/* ------------------------------------------- Named module functions */

static sxml_status call_tokenize(const sxml_function_call *call,
                                 sxml_sequence *result) {
    lex_single_item_result lexer_arg = {0};
    sxml_status status =
        lex_read_single_item(call, lex_call_argument(call, 0), &lexer_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_compiled_lexer *lexer = NULL;
    status = lex_extract_lexer(call, lexer_arg.item, &lexer);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    lex_single_item_result text_arg = {0};
    status = lex_read_single_item(call, lex_call_argument(call, 1), &text_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_string text_string = {0};
    if (!text_arg.is_present || !lex_item_as_string(text_arg.item, &text_string)) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "lex:tokenize expects a string input")});
    }

    lex_mode_option_state mode_state = {0};
    lex_mode_stack_initialize(&mode_state.stack, lex_call_allocator(call));

    lex_tokenize_request request = {
        .lexer = lexer,
        .text_item = text_arg.item,
        .text_string = text_string,
        .initial_modes = {.modes = NULL, .count = 0},
        .start_codepoint = 1U,
        .includes_positions = false,
        .outputs_xml = false,
        .has_stop_kind = false,
    };

    lex_single_item_result options_arg = {0};
    status =
        lex_read_single_item(call, lex_call_argument(call, 2), &options_arg);
    if (status == SXML_STATUS_OK && options_arg.is_present) {
        if (sxml_item_get_kind(options_arg.item) != SXML_ITEM_KIND_MAP) {
            status = lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "lex:tokenize options must be a map")});
        }
        size_t option_count = 0;
        if (status == SXML_STATUS_OK) {
            status = sxml_map_get_size(options_arg.item, &option_count);
        }
        for (size_t index = 0; status == SXML_STATUS_OK && index < option_count;
             index += 1U) {
            sxml_map_entry entry = {0};
            status = sxml_map_get_entry(options_arg.item, index, &entry);
            if (status != SXML_STATUS_OK) {
                break;
            }
            sxml_byte_view key = {0};
            if (!lex_item_as_string_bytes(entry.key, &key)) {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Option keys must be strings")});
                break;
            }
            status = lex_parse_mode_option(
                call,
                (lex_mode_option_input){
                    .lexer = lexer, .key = key, .value = entry.value},
                &mode_state);
            if (status != SXML_STATUS_OK || mode_state.handled) {
                continue;
            }
            lex_single_item_result value = {0};
            status = lex_read_single_item(call, entry.value, &value);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (!value.is_present || value.is_multiple) {
                continue;
            }
            if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("start"))) {
                int64_t start_value = 0;
                if (!lex_item_as_integer(value.item, &start_value) ||
                    start_value < 1) {
                    status = lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Option 'start' must be an integer >= 1")});
                    break;
                }
                request.start_codepoint = (size_t)start_value;
            } else if (lex_bytes_equal(
                           key, SXML_BYTE_VIEW_FROM_LITERAL("positions"))) {
                lex_boolean_value parsed = {0};
                if (!lex_item_as_boolean(value.item, &parsed)) {
                    status = lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Option 'positions' must be xs:boolean")});
                    break;
                }
                request.includes_positions = parsed.flag;
            } else if (lex_bytes_equal(key,
                                       SXML_BYTE_VIEW_FROM_LITERAL("format"))) {
                sxml_byte_view format = {0};
                if (!lex_item_as_string_bytes(value.item, &format)) {
                    status = lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Option 'format' must be 'records' or 'xml'")});
                    break;
                }
                if (lex_bytes_equal(format,
                                    SXML_BYTE_VIEW_FROM_LITERAL("xml"))) {
                    request.outputs_xml = true;
                } else if (lex_bytes_equal(
                               format,
                               SXML_BYTE_VIEW_FROM_LITERAL("records"))) {
                    request.outputs_xml = false;
                } else {
                    status = lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Option 'format' must be 'records' or 'xml'")});
                    break;
                }
            } else if (lex_bytes_equal(
                           key, SXML_BYTE_VIEW_FROM_LITERAL("stop-kind"))) {
                if (!lex_item_as_string_bytes(value.item, &request.stop_kind)) {
                    status = lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Option 'stop-kind' must be xs:string")});
                    break;
                }
                request.has_stop_kind = true;
            } else {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Unknown option in lex:tokenize")});
                break;
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        request.initial_modes = (lex_initial_modes){
            .modes = lex_mode_stack_data(&mode_state.stack),
            .count = mode_state.stack.count};
        status = lex_execute_tokenize(call, &request, result);
    }
    lex_mode_stack_release(&mode_state.stack);
    return status;
}

static sxml_status call_next(const sxml_function_call *call,
                             sxml_sequence *result) {
    lex_single_item_result lexer_arg = {0};
    sxml_status status =
        lex_read_single_item(call, lex_call_argument(call, 0), &lexer_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_compiled_lexer *lexer = NULL;
    status = lex_extract_lexer(call, lexer_arg.item, &lexer);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    lex_single_item_result text_arg = {0};
    status = lex_read_single_item(call, lex_call_argument(call, 1), &text_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_single_item_result offset_arg = {0};
    status =
        lex_read_single_item(call, lex_call_argument(call, 2), &offset_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_string text_string = {0};
    int64_t offset_value = 0;
    if (!text_arg.is_present ||
        !lex_item_as_string(text_arg.item, &text_string) ||
        !offset_arg.is_present ||
        !lex_item_as_integer(offset_arg.item, &offset_value) ||
        offset_value < 1) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "lex:next expects a string and a 1-based offset")});
    }

    lex_mode_option_state mode_state = {0};
    lex_mode_stack_initialize(&mode_state.stack, lex_call_allocator(call));

    lex_single_item_result options_arg = {0};
    status =
        lex_read_single_item(call, lex_call_argument(call, 3), &options_arg);
    if (status == SXML_STATUS_OK && options_arg.is_present) {
        if (sxml_item_get_kind(options_arg.item) != SXML_ITEM_KIND_MAP) {
            status = lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "lex:next options must be a map")});
        }
        size_t option_count = 0;
        if (status == SXML_STATUS_OK) {
            status = sxml_map_get_size(options_arg.item, &option_count);
        }
        for (size_t index = 0; status == SXML_STATUS_OK && index < option_count;
             index += 1U) {
            sxml_map_entry entry = {0};
            status = sxml_map_get_entry(options_arg.item, index, &entry);
            if (status != SXML_STATUS_OK) {
                break;
            }
            sxml_byte_view key = {0};
            if (!lex_item_as_string_bytes(entry.key, &key)) {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Option keys must be strings")});
                break;
            }
            status = lex_parse_mode_option(
                call,
                (lex_mode_option_input){
                    .lexer = lexer, .key = key, .value = entry.value},
                &mode_state);
            if (status == SXML_STATUS_OK && !mode_state.handled) {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Unknown option in lex:next")});
            }
        }
    }

    if (status == SXML_STATUS_OK) {
        status = lex_execute_next(
            call,
            &(lex_next_request){
                .lexer = lexer,
                .text_item = text_arg.item,
                .text_string = text_string,
                .start_codepoint = (size_t)offset_value,
                .initial_modes = {.modes = lex_mode_stack_data(&mode_state.stack),
                                  .count = mode_state.stack.count}},
            result);
    }
    lex_mode_stack_release(&mode_state.stack);
    return status;
}

static sxml_status call_scan_until(const sxml_function_call *call,
                                   sxml_sequence *result) {
    lex_single_item_result lexer_arg = {0};
    sxml_status status =
        lex_read_single_item(call, lex_call_argument(call, 0), &lexer_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_compiled_lexer *lexer = NULL;
    status = lex_extract_lexer(call, lexer_arg.item, &lexer);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    lex_single_item_result text_arg = {0};
    status = lex_read_single_item(call, lex_call_argument(call, 1), &text_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_single_item_result offset_arg = {0};
    status =
        lex_read_single_item(call, lex_call_argument(call, 2), &offset_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lex_single_item_result triggers_arg = {0};
    status =
        lex_read_single_item(call, lex_call_argument(call, 3), &triggers_arg);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    sxml_string text_string = {0};
    int64_t offset_value = 0;
    if (!text_arg.is_present ||
        !lex_item_as_string(text_arg.item, &text_string) ||
        !offset_arg.is_present ||
        !lex_item_as_integer(offset_arg.item, &offset_value) ||
        offset_value < 1 || !triggers_arg.is_present ||
        sxml_item_get_kind(triggers_arg.item) != SXML_ITEM_KIND_MAP) {
        return lex_report_error(
            call,
            (lex_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "lex:scan-until expects a lexer, string, 1-based offset, "
                    "and triggers map")});
    }

    lex_mode_option_state mode_state = {0};
    lex_mode_stack_initialize(&mode_state.stack, lex_call_allocator(call));

    lex_scan_until_request request = {
        .lexer = lexer,
        .text_item = text_arg.item,
        .text_string = text_string,
        .start_codepoint = (size_t)offset_value,
        .triggers_map = triggers_arg.item,
        .initial_modes = {.modes = NULL, .count = 0},
        .collects_passthrough = true,
    };

    lex_single_item_result options_arg = {0};
    status =
        lex_read_single_item(call, lex_call_argument(call, 4), &options_arg);
    if (status == SXML_STATUS_OK && options_arg.is_present) {
        if (sxml_item_get_kind(options_arg.item) != SXML_ITEM_KIND_MAP) {
            status = lex_report_error(
                call,
                (lex_error_text){
                    .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                    .description = SXML_BYTE_VIEW_FROM_LITERAL(
                        "lex:scan-until options must be a map")});
        }
        size_t option_count = 0;
        if (status == SXML_STATUS_OK) {
            status = sxml_map_get_size(options_arg.item, &option_count);
        }
        for (size_t index = 0; status == SXML_STATUS_OK && index < option_count;
             index += 1U) {
            sxml_map_entry entry = {0};
            status = sxml_map_get_entry(options_arg.item, index, &entry);
            if (status != SXML_STATUS_OK) {
                break;
            }
            sxml_byte_view key = {0};
            if (!lex_item_as_string_bytes(entry.key, &key)) {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Option keys must be strings")});
                break;
            }
            status = lex_parse_mode_option(
                call,
                (lex_mode_option_input){
                    .lexer = lexer, .key = key, .value = entry.value},
                &mode_state);
            if (status != SXML_STATUS_OK || mode_state.handled) {
                continue;
            }
            lex_single_item_result value = {0};
            status = lex_read_single_item(call, entry.value, &value);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (!value.is_present || value.is_multiple) {
                continue;
            }
            if (lex_bytes_equal(key, SXML_BYTE_VIEW_FROM_LITERAL("collect"))) {
                lex_boolean_value parsed = {0};
                if (!lex_item_as_boolean(value.item, &parsed)) {
                    status = lex_report_error(
                        call,
                        (lex_error_text){
                            .local_name =
                                SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                                "Option 'collect' must be xs:boolean")});
                    break;
                }
                request.collects_passthrough = parsed.flag;
            } else {
                status = lex_report_error(
                    call,
                    (lex_error_text){
                        .local_name =
                            SXML_BYTE_VIEW_FROM_LITERAL("invalid-spec"),
                        .description = SXML_BYTE_VIEW_FROM_LITERAL(
                            "Unknown option in lex:scan-until")});
                break;
            }
        }
    }

    if (status == SXML_STATUS_OK) {
        request.initial_modes = (lex_initial_modes){
            .modes = lex_mode_stack_data(&mode_state.stack),
            .count = mode_state.stack.count};
        status = lex_execute_scan_until(call, &request, result);
    }
    lex_mode_stack_release(&mode_state.stack);
    return status;
}

/* ------------------------------------------- Function table & feature */

static const sxml_function_parameter compile_parameters[] = {
    SXML_REQUIRED_PARAMETER("spec", "map(*)"),
};

static const sxml_function_parameter tokenize_parameters[] = {
    SXML_REQUIRED_PARAMETER("lexer", "map(*)"),
    SXML_REQUIRED_PARAMETER("text", "xs:string"),
    SXML_OPTIONAL_PARAMETER("options", "map(*)?"),
};

static const sxml_function_parameter next_parameters[] = {
    SXML_REQUIRED_PARAMETER("lexer", "map(*)"),
    SXML_REQUIRED_PARAMETER("text", "xs:string"),
    SXML_REQUIRED_PARAMETER("offset", "xs:integer"),
    SXML_OPTIONAL_PARAMETER("options", "map(*)?"),
};

static const sxml_function_parameter scan_until_parameters[] = {
    SXML_REQUIRED_PARAMETER("lexer", "map(*)"),
    SXML_REQUIRED_PARAMETER("text", "xs:string"),
    SXML_REQUIRED_PARAMETER("offset", "xs:integer"),
    SXML_REQUIRED_PARAMETER("triggers", "map(*)"),
    SXML_OPTIONAL_PARAMETER("options", "map(*)?"),
};

#define SXML_LEX_ROW(name_text, parameter_array, result_text, body)             \
    {                                                                           \
        .function_namespace = SXML_NAMESPACE_LEX,                               \
        .properties = SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT,                \
        .local_name = SXML_BYTE_VIEW_INITIALIZER(name_text),                    \
        .parameters = {(parameter_array),                                       \
                       sizeof(parameter_array) / sizeof((parameter_array)[0])}, \
        .result_type = SXML_BYTE_VIEW_INITIALIZER(result_text),                 \
        .call = (body),                                                         \
        .resumable_body = NULL                                                  \
    }

static const sxml_native_function lex_functions[] = {
    SXML_LEX_ROW("compile", compile_parameters, "map(xs:string, function(*))",
                 call_compile),
    SXML_LEX_ROW("tokenize", tokenize_parameters, "item()*", call_tokenize),
    SXML_LEX_ROW("next", next_parameters, "map(*)?", call_next),
    SXML_LEX_ROW("scan-until", scan_until_parameters, "map(*)",
                 call_scan_until),
};

/* Not named sxml_function_library_<part>: not a registered part (D191). */
static const sxml_native_function_view lex_library_functions =
    SXML_LIBRARY_PART(lex_functions);

static const sxml_optional_feature_namespace_binding lex_namespace_bindings[] = {
    {.namespace_prefix = SXML_BYTE_VIEW_INITIALIZER("lex"),
     .namespace_uri = SXML_BYTE_VIEW_INITIALIZER("urn:sxml:lex")},
};

const sxml_optional_feature_definition sxml_lex_feature_definition = {
    .feature_kind = SXML_OPTIONAL_FEATURE_KIND_LEX,
    .feature_name = SXML_BYTE_VIEW_INITIALIZER("lex"),
    .operations = &lex_library_functions,
    .finalize_state = NULL,
    .library_functions = &lex_library_functions,
    .namespace_bindings = {.bindings = lex_namespace_bindings,
                           .binding_count = sizeof(lex_namespace_bindings) /
                                            sizeof(lex_namespace_bindings[0])},
};

sxml_optional_feature sxml_lex_feature(void) {
    return (sxml_optional_feature){.definition = &sxml_lex_feature_definition};
}

