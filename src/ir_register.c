/* Lower the supported report shape from resolved XQuery IR. The recognizer
   accounts for all bindings in the region, including coercions. Anything
   outside this fragment simply keeps its original evaluator. */
#include "register_plan_internal.h"

#include "function_library_internal.h"
#include "text_form_internal.h"

#include <stdalign.h>
#include <string.h>

typedef struct {
    const sxml_ir_unit *unit;
    sxml_ir_expression_index expression;
} reader;

static const sxml_ir_expression *current(reader row) {
    return sxml_ir_unit_get_expression(row.unit, row.expression);
}

static bool reads(sxml_ir_atom atom, sxml_ir_slot slot) {
    return atom.atom_kind == SXML_IR_ATOM_KIND_SLOT && atom.slot.value == slot.value;
}

static const sxml_ir_expression *take_let(reader *row, sxml_ir_slot *slot) {
    const sxml_ir_expression *expression = current(*row);
    if (expression->expression_kind != SXML_IR_EXPRESSION_KIND_LET ||
        expression->let.is_content || expression->let.is_deferred) {
        return NULL;
    }
    const sxml_ir_expression *value =
        sxml_ir_unit_get_expression(row->unit, expression->let.bound_expression);
    if (value->deferred_input.value != 0) {
        return NULL;
    }
    *slot = expression->let.variable;
    row->expression = expression->let.body;
    return value;
}

static bool take_order(reader *row, sxml_ir_slot input, sxml_ir_slot *output) {
    const sxml_ir_expression *bound = take_let(row, output);
    return bound != NULL && bound->expression_kind == SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER &&
           reads(bound->document_order.input, input);
}

static bool take_coerce(reader *row, sxml_ir_slot input, sxml_builtin_type type,
                        sxml_occurrence occurrence, sxml_ir_slot *output) {
    const sxml_ir_expression *bound = take_let(row, output);
    return bound != NULL && bound->expression_kind == SXML_IR_EXPRESSION_KIND_COERCE &&
           reads(bound->coercion.value, input) &&
           bound->coercion.role == SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT &&
           bound->coercion.sequence_type.item_type.index == (uint32_t)type &&
           bound->coercion.sequence_type.occurrence == occurrence;
}

/* Require the actual built-in implementation, even for an embedding
   with additional native functions. */
static sxml_ir_atom_view call_arguments(const sxml_ir_unit *unit,
                                        const sxml_ir_expression *expression,
                                        sxml_byte_view name) {
    if (expression == NULL || expression->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
        expression->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
        return (sxml_ir_atom_view){0};
    }
    const sxml_native_function *target = expression->static_call.target.native_function;
    if (!sxml_byte_view_equals(target->local_name, name)) {
        return (sxml_ir_atom_view){0};
    }
    for (size_t i = 0; i < sxml_function_library_string.native_function_count; ++i) {
        if (target == &sxml_function_library_string.native_functions[i]) {
            return sxml_ir_unit_get_atoms(unit, expression->static_call.arguments);
        }
    }
    return (sxml_ir_atom_view){0};
}

static bool integer(const sxml_ir_unit *unit, sxml_ir_atom atom, uint64_t *value) {
    if (atom.atom_kind != SXML_IR_ATOM_KIND_CONSTANT) {
        return false;
    }
    const sxml_item item = sxml_ir_unit_get_constant(unit, atom.constant).content;
    sxml_atomic_datum datum;
    if (sxml_item_get_type_annotation(item).index != SXML_TYPE_XS_INTEGER ||
        sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_INTEGER || datum.datum_details.integer < 0) {
        return false;
    }
    *value = (uint64_t)datum.datum_details.integer;
    return true;
}

static bool pipe_character(const sxml_ir_unit *unit, sxml_ir_atom atom) {
    if (atom.atom_kind != SXML_IR_ATOM_KIND_CONSTANT) {
        return false;
    }
    const sxml_item item = sxml_ir_unit_get_constant(unit, atom.constant).content;
    sxml_atomic_datum datum;
    return sxml_item_get_type_annotation(item).index == SXML_TYPE_XS_STRING &&
           sxml_atomic_item_get_datum(item, &datum) == SXML_STATUS_OK &&
           sxml_byte_view_equals(datum.datum_details.string.utf8, SXML_BYTE_VIEW_FROM_LITERAL("|"));
}

static bool take_path(reader *row, sxml_ir_slot input, sxml_forward_path *path,
                      sxml_ir_slot *output) {
    const sxml_ir_expression *binding = current(*row);
    if (binding->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return false;
    }
    sxml_ir_slot raw;
    return take_let(row, &raw) != NULL &&
           sxml_ir_describe_forward_path(row->unit, binding->let.bound_expression, input, path) &&
           take_order(row, raw, output);
}

static bool take_field(reader *row, sxml_ir_slot source, bool attribute,
                       sxml_register_field *field, sxml_ir_slot *output) {
    sxml_forward_path path;
    if (!take_path(row, source, &path, output) || path.count != 1 ||
        path.steps[0].axis != SXML_AXIS_CHILD) {
        return false;
    }
    *field = (sxml_register_field){.child = path.steps[0].name};
    if (!attribute) {
        return true;
    }
    if (!take_path(row, *output, &path, output) || path.count != 1 ||
        path.steps[0].axis != SXML_AXIS_ATTRIBUTE) {
        return false;
    }
    field->attribute = path.steps[0].name;
    return true;
}

static bool compile_row(reader row, sxml_ir_slot focus, sxml_register_plan *plan) {
    sxml_ir_slot price, cast_slot, comparison_slot;
    if (!take_field(&row, focus, false, &plan->fields[0], &price)) {
        return false;
    }
    const sxml_ir_expression *cast = take_let(&row, &cast_slot);
    const sxml_ir_expression *comparison = take_let(&row, &comparison_slot);
    if (cast == NULL || cast->expression_kind != SXML_IR_EXPRESSION_KIND_CAST ||
        cast->cast.target_type.index != SXML_TYPE_XS_DECIMAL || !cast->cast.allows_empty ||
        !reads(cast->cast.value, price) ||
        comparison == NULL || comparison->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY ||
        comparison->binary.operator != SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL ||
        !reads(comparison->binary.left_operand, cast_slot) ||
        !integer(row.unit, comparison->binary.right_operand, &plan->minimum)) {
        return false;
    }
    const sxml_ir_expression *conditional = current(row);
    if (conditional->expression_kind != SXML_IR_EXPRESSION_KIND_CONDITIONAL ||
        !reads(conditional->conditional.condition, comparison_slot)) {
        return false;
    }
    const sxml_ir_expression *otherwise =
        sxml_ir_unit_get_expression(row.unit, conditional->conditional.else_branch);
    if (otherwise->expression_kind != SXML_IR_EXPRESSION_KIND_SEQUENCE ||
        sxml_ir_unit_get_atoms(row.unit, otherwise->sequence).atom_count != 0) {
        return false;
    }
    row.expression = conditional->conditional.then_branch;
    sxml_ir_slot fields[3], operands[3];
    sxml_register_field repeated;
    if (!take_field(&row, focus, true, &plan->fields[1], &fields[0]) ||
        !take_field(&row, focus, true, &plan->fields[2], &fields[1]) ||
        !take_field(&row, focus, false, &repeated, &fields[2]) ||
        repeated.child.index != plan->fields[0].child.index) {
        return false;
    }
    for (size_t i = 0; i < 3; ++i) {
        if (!take_coerce(&row, fields[i], SXML_TYPE_XS_ANY_ATOMIC_TYPE,
                         SXML_OCCURRENCE_ZERO_OR_MORE, &operands[i])) {
            return false;
        }
    }
    const sxml_ir_atom_view args =
        call_arguments(row.unit, current(row), SXML_BYTE_VIEW_FROM_LITERAL("concat"));
    return args.atom_count == 5 && reads(args.atoms[0], operands[0]) &&
           pipe_character(row.unit, args.atoms[1]) && reads(args.atoms[2], operands[1]) &&
           pipe_character(row.unit, args.atoms[3]) && reads(args.atoms[4], operands[2]);
}

static bool compile_report(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *entry = current(row);
    if (entry->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return false;
    }
    const sxml_ir_expression *scan =
        sxml_ir_unit_get_expression(row.unit, entry->let.bound_expression);
    if (scan->forward_path == NULL) {
        return false;
    }
    plan->entry = row.expression;
    plan->path = scan->forward_path;
    for (size_t i = 0; i < plan->path->count; ++i) {
        if (plan->path->steps[i].axis != SXML_AXIS_CHILD) {
            return false;
        }
    }
    sxml_ir_slot raw, rows, output, sep, values, separator;
    if (take_let(&row, &raw) == NULL || !take_order(&row, raw, &rows)) {
        return false;
    }
    const sxml_ir_expression *map = take_let(&row, &output);
    if (map == NULL || map->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        map->map.flags != 0 || !reads(map->map.input, rows) ||
        map->map.focus.context_position.value != 0 || map->map.focus.context_size.value != 0 ||
        !compile_row((reader){row.unit, map->map.body}, map->map.focus.context_value, plan)) {
        return false;
    }
    const sxml_ir_expression *newline = take_let(&row, &sep);
    const sxml_ir_atom_view cp =
        call_arguments(row.unit, newline, SXML_BYTE_VIEW_FROM_LITERAL("codepoints-to-string"));
    uint64_t codepoint;
    if (cp.atom_count != 1 || !integer(row.unit, cp.atoms[0], &codepoint) || codepoint != 10 ||
        !take_coerce(&row, output, SXML_TYPE_XS_ANY_ATOMIC_TYPE, SXML_OCCURRENCE_ZERO_OR_MORE, &values) ||
        !take_coerce(&row, sep, SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE, &separator)) {
        return false;
    }
    const sxml_ir_atom_view args =
        call_arguments(row.unit, current(row), SXML_BYTE_VIEW_FROM_LITERAL("string-join"));
    return args.atom_count == 2 && reads(args.atoms[0], values) && reads(args.atoms[1], separator);
}

void sxml_ir_compile_register_plan(sxml_ir_unit *unit) {
    const sxml_ir_function *main = sxml_ir_unit_get_function(unit, (sxml_ir_function_index){.value = 1});
    reader row = {unit, main->body};
    while (current(row)->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
        sxml_register_plan plan = {.instructions = {
            {SXML_REGISTER_OPEN_PATH, 0, 0},
            {SXML_REGISTER_OPEN_TEXT, 0, 0},
            {SXML_REGISTER_NEXT, 0, 10},
            {SXML_REGISTER_READ_FIELD, 0, 0},
            {SXML_REGISTER_DECIMAL_GE, 0, 0},
            {SXML_REGISTER_JUMP_FALSE, 0, 2},
            {SXML_REGISTER_READ_FIELD, 1, 1},
            {SXML_REGISTER_READ_FIELD, 2, 2},
            {SXML_REGISTER_APPEND_ROW, 0, 0},
            {SXML_REGISTER_JUMP, 0, 2},
            {SXML_REGISTER_FINISH_TEXT, 0, 0},
        }};
        if (compile_report(row, &plan)) {
            void *memory = NULL;
            if (sxml_allocator_allocate(unit->allocator,
                    (sxml_allocation_request){.byte_count = sizeof(plan), .alignment = alignof(sxml_register_plan)},
                    &memory) == SXML_STATUS_OK) {
                unit->register_plan = memory;
                *unit->register_plan = plan;
            }
            return;
        }
        row.expression = current(row)->let.body;
    }
}

static void write_name(sxml_text_form_writer *out, sxml_name_pool *pool, sxml_name_identifier id) {
    sxml_name_parts parts;
    if (sxml_name_pool_get_name_parts(pool, id, &parts) == SXML_STATUS_OK) {
        if (parts.namespace_uri.index != 0) {
            sxml_byte_view uri;
            if (sxml_name_pool_get_namespace_uri(pool, parts.namespace_uri, &uri) == SXML_STATUS_OK) {
                sxml_text_form_write_text(out, "Q{");
                sxml_text_form_write_bytes(out, uri);
                sxml_text_form_write_text(out, "}");
            }
        }
        sxml_text_form_write_bytes(out, parts.local_name);
    }
}

sxml_status sxml_register_plan_write(const sxml_ir_unit *unit, sxml_memory_view output,
                                     size_t *byte_count) {
    if (byte_count == NULL || (output.bytes == NULL && output.byte_count != 0)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_text_form_writer out = {.output = output};
    const sxml_register_plan *plan = unit->register_plan;
    if (plan == NULL) {
        sxml_text_form_write_text(&out, "Ordinary IR\n");
    } else {
        static const char *names[] = {"OpenPath", "OpenText", "Next", "ReadField", "DecimalGE",
            "JumpFalse", "AppendRow", "Jump", "FinishText"};
        sxml_name_pool *pool = sxml_item_heap_get_name_pool(unit->item_heap);
        sxml_text_form_write_text(&out, "Register plan (ordinary IR fallback)\n");
        for (size_t i = 0; i < SXML_REGISTER_REPORT_INSTRUCTION_COUNT; ++i) {
            const sxml_register_instruction instruction = plan->instructions[i];
            sxml_text_form_write_unsigned(&out, i);
            sxml_text_form_write_text(&out, " ");
            sxml_text_form_write_text(&out, names[instruction.opcode]);
            switch (instruction.opcode) {
            case SXML_REGISTER_OPEN_PATH:
                sxml_text_form_write_text(&out, " c0 <- ");
                for (size_t step = 0; step < plan->path->count; ++step) {
                    sxml_text_form_write_text(&out, "/");
                    write_name(&out, pool, plan->path->steps[step].name);
                }
                break;
            case SXML_REGISTER_READ_FIELD: {
                const sxml_register_field field = plan->fields[instruction.a];
                sxml_text_form_write_text(&out, " r0/");
                write_name(&out, pool, field.child);
                if (field.attribute.index != 0) {
                    sxml_text_form_write_text(&out, "/@");
                    write_name(&out, pool, field.attribute);
                }
                sxml_text_form_write_text(&out, " -> t");
                sxml_text_form_write_unsigned(&out, instruction.b);
                break;
            }
            case SXML_REGISTER_DECIMAL_GE:
                sxml_text_form_write_text(&out, " t0 >= ");
                sxml_text_form_write_unsigned(&out, plan->minimum);
                sxml_text_form_write_text(&out, " -> p0");
                break;
            case SXML_REGISTER_NEXT:
                sxml_text_form_write_text(&out, " c0 -> r0; end ");
                sxml_text_form_write_unsigned(&out, instruction.b);
                break;
            case SXML_REGISTER_JUMP_FALSE:
                sxml_text_form_write_text(&out, " p0 -> ");
                sxml_text_form_write_unsigned(&out, instruction.b);
                break;
            case SXML_REGISTER_JUMP:
                sxml_text_form_write_text(&out, " ");
                sxml_text_form_write_unsigned(&out, instruction.b);
                break;
            case SXML_REGISTER_OPEN_TEXT:
                sxml_text_form_write_text(&out, " separator LF");
                break;
            case SXML_REGISTER_APPEND_ROW:
                sxml_text_form_write_text(&out, " t1 | t2 | t0");
                break;
            case SXML_REGISTER_FINISH_TEXT:
                break;
            }
            sxml_text_form_write_text(&out, "\n");
        }
    }
    *byte_count = out.byte_count;
    return out.byte_count > output.byte_count ? SXML_STATUS_CAPACITY_EXCEEDED : SXML_STATUS_OK;
}
