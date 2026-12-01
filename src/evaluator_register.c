/* Register execution for the report fragment. Only the completed output
   escapes. Unsupported data discards the buffer and resumes the IR. */
#include "register_plan_internal.h"

#include "evaluator_internal.h"

typedef struct {
    sxml_named_axis_cursor levels[SXML_FORWARD_PATH_MAX_STEPS];
    size_t depth;
} path_cursor;

static bool next_row(path_cursor *cursor, const sxml_forward_path *path,
                      sxml_node_reference *row) {
    for (;;) {
        if (sxml_arena_named_axis_next(&cursor->levels[cursor->depth], row)) {
            if (cursor->depth + 1 == path->count) {
                return true;
            }
            cursor->depth += 1;
            sxml_arena_named_axis_start(*row, SXML_AXIS_CHILD, path->steps[cursor->depth].name,
                                       &cursor->levels[cursor->depth]);
        } else if (cursor->depth == 0) {
            return false;
        } else {
            cursor->depth -= 1;
        }
    }
}

static bool read_field(sxml_node_reference row, sxml_register_field field, sxml_byte_view *text) {
    sxml_named_axis_cursor cursor;
    sxml_arena_named_axis_start(row, SXML_AXIS_CHILD, field.child, &cursor);
    sxml_node_reference child;
    *text = (sxml_byte_view){0};
    if (!sxml_arena_named_axis_next(&cursor, &child)) {
        return true;
    }
    sxml_node_reference extra;
    if (sxml_arena_named_axis_next(&cursor, &extra)) {
        return false;
    }
    if (field.attribute.index != 0) {
        sxml_arena_named_axis_start(child, SXML_AXIS_ATTRIBUTE, field.attribute, &cursor);
        if (!sxml_arena_named_axis_next(&cursor, &child)) {
            return true;
        }
    }
    return sxml_arena_flat_untyped_text(child, text);
}

/* Exact for unsigned decimal lexicals with a nonnegative integer on the
   right. The integer part alone decides >=. Validate every digit even
   after the comparison is decided. Other lexicals use the XDM cast. */
static bool decimal_ge(sxml_byte_view text, uint64_t minimum, bool *passes) {
    *passes = false;
    if (text.bytes == NULL) {
        return true; /* xs:decimal(()) ge N is empty, hence false as a guard. */
    }
    if (text.byte_count > 18) {
        return false;
    }
    size_t offset = 0;
    uint64_t integer = 0;
    while (offset < text.byte_count && text.bytes[offset] >= '0' && text.bytes[offset] <= '9') {
        const uint64_t digit = (uint64_t)(text.bytes[offset] - '0');
        if (integer < minimum) {
            integer = integer * 10 + digit;
        }
        offset += 1;
    }
    if (offset == 0) {
        return false;
    }
    if (offset < text.byte_count && text.bytes[offset] == '.') {
        offset += 1;
        while (offset < text.byte_count && text.bytes[offset] >= '0' && text.bytes[offset] <= '9') {
            offset += 1;
        }
    }
    *passes = integer >= minimum;
    return offset == text.byte_count;
}

static sxml_status append_row(sxml_output_stream stream, bool has_rows,
                               const sxml_byte_view *text) {
    const sxml_byte_view parts[] = {
        has_rows ? SXML_BYTE_VIEW_FROM_LITERAL("\n") : (sxml_byte_view){0},
        text[1], SXML_BYTE_VIEW_FROM_LITERAL("|"), text[2],
        SXML_BYTE_VIEW_FROM_LITERAL("|"), text[0],
    };
    sxml_status status = SXML_STATUS_OK;
    for (size_t i = 0; status == SXML_STATUS_OK && i < sizeof(parts) / sizeof(*parts); ++i) {
        if (parts[i].byte_count != 0) {
            status = sxml_output_stream_write(stream, parts[i]);
        }
    }
    return status;
}

static sxml_status finish_text(sxml_item_heap *heap, sxml_byte_view text, sxml_sequence *result) {
    sxml_string string;
    sxml_status status = sxml_string_from_utf8(text, &string);
    if (status == SXML_STATUS_OK) {
        sxml_item item;
        status = sxml_atomic_item_make(heap,
            &(sxml_atomic_item_request){.type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING, .datum_details.string = string}},
            &item);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(item);
        }
    }
    return status;
}

sxml_status sxml_register_plan_run(sxml_dynamic_context *context, const sxml_register_plan *plan,
                                   sxml_node_reference root, bool *handled, sxml_sequence *result) {
    /* Use the ordinary evaluator for explicit budgets and near exhaustion.
       This upper bound also covers named-field scans and the IR boundary. */
    const uint32_t node_count = sxml_tree_get_node_count(root.tree);
    const uint64_t budget_bound = 64 + (uint64_t)node_count * 64;
    *handled = false;
    if (root.node_index.index >= node_count ||
        context->maximum_evaluation_step_count != SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_STEP_COUNT ||
        budget_bound > context->maximum_evaluation_step_count - context->evaluation_step_count) {
        return SXML_STATUS_OK;
    }
    path_cursor cursor = {0};
    sxml_node_reference row = {0};
    sxml_byte_view text[3] = {0};
    bool predicate = false;
    sxml_output_buffer *buffer = NULL;
    sxml_output_stream stream = {0};
    bool has_rows = false;
    bool supported = true;
    bool finished = false;
    uint64_t steps = 0;
    sxml_status status = SXML_STATUS_OK;
    size_t pc = 0;
    while (status == SXML_STATUS_OK && supported && !finished) {
        const sxml_register_instruction instruction = plan->instructions[pc++];
        steps += 1;
        switch (instruction.opcode) {
        case SXML_REGISTER_OPEN_PATH:
            sxml_arena_named_axis_start(root, SXML_AXIS_CHILD, plan->path->steps[0].name,
                                       &cursor.levels[0]);
            break;
        case SXML_REGISTER_OPEN_TEXT:
            status = sxml_output_buffer_create(context->allocator,
                &(sxml_output_buffer_configuration){.allocator = context->allocator}, &buffer);
            if (status == SXML_STATUS_OK) {
                stream = sxml_output_buffer_as_output_stream(buffer);
            }
            break;
        case SXML_REGISTER_NEXT:
            if (!next_row(&cursor, plan->path, &row)) {
                pc = instruction.b;
            }
            break;
        case SXML_REGISTER_READ_FIELD:
            supported = read_field(row, plan->fields[instruction.a], &text[instruction.b]);
            break;
        case SXML_REGISTER_DECIMAL_GE:
            supported = decimal_ge(text[instruction.a], plan->minimum, &predicate);
            break;
        case SXML_REGISTER_JUMP_FALSE:
            if (!predicate) {
                pc = instruction.b;
            }
            break;
        case SXML_REGISTER_APPEND_ROW:
            status = append_row(stream, has_rows, text);
            has_rows = true;
            break;
        case SXML_REGISTER_JUMP:
            pc = instruction.b;
            break;
        case SXML_REGISTER_FINISH_TEXT:
            finished = true;
            break;
        }
    }
    *handled = supported;
    if (status == SXML_STATUS_OK && finished) {
        status = sxml_dynamic_context_charge_steps(context, steps);
        if (status == SXML_STATUS_OK) {
            status = finish_text(context->item_heap, sxml_output_buffer_get_bytes(buffer), result);
        }
    }
    sxml_output_buffer_destroy(buffer);
    return status;
}
