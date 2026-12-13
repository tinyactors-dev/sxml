/* Lower the supported report shape from resolved XQuery IR. The recognizer
   accounts for all bindings in the region, including coercions. Anything
   outside this fragment simply keeps its original evaluator. */
#include "register_plan_internal.h"
#include "scalar_plan_internal.h"

#include "function_library_internal.h"
#include "ir_pass_internal.h"
#include "memory_internal.h"
#include "operator_internal.h"
#include "text_form_internal.h"
#include "xquery_flwor_internal.h"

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

/* XSLT leaves a tail LET around a scalar select result. It has the
   same consumer as the direct expression emitted by XPath and XQuery. */
static const sxml_ir_expression *tail_value(reader row) {
    const sxml_ir_expression *value = current(row);
    while (value->expression_kind == SXML_IR_EXPRESSION_KIND_LET &&
           !value->let.is_content && !value->let.is_deferred) {
        const sxml_ir_expression *body =
            sxml_ir_unit_get_expression(row.unit, value->let.body);
        if (body->expression_kind != SXML_IR_EXPRESSION_KIND_ATOM ||
            !reads(body->atom, value->let.variable)) {
            break;
        }
        value = sxml_ir_unit_get_expression(row.unit, value->let.bound_expression);
        if (value->deferred_input.value != 0) {
            break;
        }
    }
    return value;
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

/* A function argument coercion of the input slot to a sequence type. */
typedef struct expected_coercion {
    sxml_ir_slot input;
    sxml_builtin_type type;
    sxml_occurrence occurrence;
} expected_coercion;

static bool take_coerce(reader *row, expected_coercion expected, sxml_ir_slot *output) {
    const sxml_ir_expression *bound = take_let(row, output);
    return bound != NULL && bound->expression_kind == SXML_IR_EXPRESSION_KIND_COERCE &&
           reads(bound->coercion.value, expected.input) &&
           bound->coercion.role == SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT &&
           bound->coercion.sequence_type.item_type.index == (uint32_t)expected.type &&
           bound->coercion.sequence_type.occurrence == expected.occurrence;
}

/* Require the actual built-in implementation, even for an embedding
   with additional native functions. */
static bool is_builtin_call(const sxml_ir_expression *expression, sxml_byte_view name) {
    if (expression == NULL || expression->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
        expression->deferred_input.value != 0 ||
        expression->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
        return false;
    }
    const sxml_native_function *target = expression->static_call.target.native_function;
    if (!sxml_byte_view_equals(target->local_name, name)) {
        return false;
    }
    const sxml_native_function_view libraries[] = {sxml_function_library_string,
                                                     sxml_function_library_sequence,
                                                     sxml_function_library_numeric,
                                                     sxml_function_library_map,
                                                     sxml_function_library_array};
    for (size_t library = 0; library < sizeof(libraries) / sizeof(*libraries); ++library) {
        for (size_t function = 0; function < libraries[library].native_function_count; ++function) {
            if (target == &libraries[library].native_functions[function]) {
                return true;
            }
        }
    }
    return false;
}

static sxml_ir_atom_view call_arguments(const sxml_ir_unit *unit,
                                        const sxml_ir_expression *expression,
                                        sxml_byte_view name) {
    return expression != NULL && is_builtin_call(expression, name)
        ? sxml_ir_unit_get_atoms(unit, expression->static_call.arguments) : (sxml_ir_atom_view){0};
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

static bool string_constant(const sxml_ir_unit *unit, sxml_ir_atom atom,
                             sxml_byte_view *text) {
    if (atom.atom_kind != SXML_IR_ATOM_KIND_CONSTANT) {
        return false;
    }
    const sxml_item item = sxml_ir_unit_get_constant(unit, atom.constant).content;
    sxml_atomic_datum datum;
    if (sxml_item_get_type_annotation(item).index != SXML_TYPE_XS_STRING ||
        sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK) {
        return false;
    }
    *text = datum.datum_details.string.utf8;
    return true;
}

static void emit(sxml_register_plan *plan, sxml_register_instruction instruction) {
    plan->instructions[plan->instruction_count++] = instruction;
}

static uint8_t emit_field(sxml_register_plan *plan, sxml_register_field field) {
    for (uint8_t field_index = 0; field_index < plan->field_count; ++field_index) {
        if (plan->fields[field_index].child.index == field.child.index &&
            plan->fields[field_index].attribute.index == field.attribute.index) {
            return field_index;
        }
    }
    const uint8_t index = plan->field_count++;
    plan->fields[index] = field;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_READ_FIELD, .operand = index,
                                           .target = index});
    return index;
}

/* A forward path the recognizer took, and the slot bound to its nodes. */
typedef struct path_binding {
    sxml_forward_path path;
    sxml_ir_slot slot;
} path_binding;

static bool take_path(reader *row, sxml_ir_slot input, path_binding *output) {
    const sxml_ir_expression *binding = current(*row);
    if (binding->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return false;
    }
    sxml_ir_slot raw;
    const sxml_ir_expression *bound = take_let(row, &raw);
    if (bound == NULL ||
        !sxml_ir_describe_forward_path(row->unit,
            (sxml_forward_path_expression){.expression = binding->let.bound_expression, .input = input},
            &output->path)) {
        return false;
    }
    reader tail = *row;
    if (take_order(&tail, raw, &output->slot)) {
        *row = tail;
        return true;
    }
    if (bound->expression_kind == SXML_IR_EXPRESSION_KIND_STEP) {
        output->slot = raw;
        return true;
    }
    return false;
}

/* The physical scans supply one XML element per row. These parameter
   types accept it without inspecting the node's name or annotation. */
static bool parameter_accepts_row(sxml_sequence_type type) {
    return (type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) != 0 &&
           (type.item_type.index == SXML_TYPE_ITEM || type.item_type.index == SXML_TYPE_GENERIC_NODE ||
            type.item_type.index == SXML_TYPE_NODE || type.item_type.index == SXML_TYPE_ELEMENT_NODE);
}

static const sxml_ir_function *read_row_function(reader *row, sxml_ir_slot input, sxml_ir_slot *output) {
    reader after_coercion = *row;
    sxml_ir_slot coerced;
    const sxml_ir_expression *check = take_let(&after_coercion, &coerced);
    if (check != NULL && check->expression_kind == SXML_IR_EXPRESSION_KIND_COERCE &&
        check->coercion.role == SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT &&
        reads(check->coercion.value, input) && parameter_accepts_row(check->coercion.sequence_type)) {
        *row = after_coercion;
        input = coerced;
    }
    const sxml_ir_expression *call = output == NULL ? tail_value(*row) : take_let(row, output);
    if (call == NULL || call->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
        call->deferred_input.value != 0 ||
        call->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION) {
        return NULL;
    }
    const sxml_ir_atom_view arguments = sxml_ir_unit_get_atoms(row->unit, call->static_call.arguments);
    if (arguments.atom_count != 1 || !reads(arguments.atoms[0], input)) {
        return NULL;
    }
    const sxml_ir_function *function = sxml_ir_unit_get_function(row->unit, call->static_call.target.function);
    sxml_type_description signature;
    if (function->parameter_count != 1 || function->defining_function.value != 0 ||
        function->captured_variables.atom_count != 0 ||
        sxml_type_registry_describe_type(sxml_item_heap_get_type_registry(row->unit->item_heap),
            function->signature, &signature) != SXML_STATUS_OK ||
        signature.variety != SXML_TYPE_VARIETY_FUNCTION ||
        signature.variety_details.function_type.parameter_types.sequence_type_count != 1 ||
        !parameter_accepts_row(signature.variety_details.function_type.parameter_types.sequence_types[0])) {
        return NULL;
    }
    return function;
}

static bool describe_field_path(const sxml_forward_path *path, sxml_register_field *field) {
    const sxml_forward_path_step first = path->steps[0];
    if (first.name.index == 0) {
        return false;
    }
    if (path->count == 1 && first.axis == SXML_AXIS_ATTRIBUTE) {
        *field = (sxml_register_field){.attribute = first.name};
        return true;
    }
    if (first.axis == SXML_AXIS_CHILD && path->count == 1) {
        *field = (sxml_register_field){.child = first.name};
        return true;
    }
    if (first.axis == SXML_AXIS_CHILD && path->count == 2 && path->steps[1].axis == SXML_AXIS_ATTRIBUTE &&
        path->steps[1].name.index != 0) {
        *field = (sxml_register_field){.child = first.name, .attribute = path->steps[1].name};
        return true;
    }
    return false;
}

/* A helper may forward its row to another simple helper, or return the
   same path that the physical reader already supports. */
/* A field the recognizer took, and the slot bound to its value. */
typedef struct field_binding {
    sxml_register_field field;
    sxml_ir_slot slot;
} field_binding;

static bool take_field_helper(reader *row, sxml_ir_slot source, field_binding *output) {
    reader tail = *row;
    const sxml_ir_function *function = read_row_function(&tail, source, &output->slot);
    const sxml_ir_slot parameter = {.value = 1};
    for (unsigned depth = 0; depth < 4 && function != NULL; ++depth) {
        sxml_forward_path path;
        if (sxml_ir_describe_forward_path(row->unit,
                (sxml_forward_path_expression){.expression = function->body, .input = parameter}, &path) &&
            describe_field_path(&path, &output->field)) {
            *row = tail;
            return true;
        }
        reader body = {row->unit, function->body};
        function = read_row_function(&body, parameter, NULL);
    }
    return false;
}

static bool take_field(reader *row, sxml_ir_slot source, field_binding *output) {
    reader tail = *row;
    path_binding child;
    if (!take_path(&tail, source, &child) || child.path.count != 1 ||
        child.path.steps[0].name.index == 0) {
        return take_field_helper(row, source, output);
    }
    const sxml_forward_path_step step = child.path.steps[0];
    if (step.axis == SXML_AXIS_ATTRIBUTE) {
        output->field = (sxml_register_field){.attribute = step.name};
        *row = tail;
        output->slot = child.slot;
        return true;
    }
    if (step.axis != SXML_AXIS_CHILD) {
        return false;
    }
    output->field = (sxml_register_field){.child = step.name};
    *row = tail;
    output->slot = child.slot;
    path_binding attribute;
    if (take_path(&tail, child.slot, &attribute) && attribute.path.count == 1 &&
        attribute.path.steps[0].axis == SXML_AXIS_ATTRIBUTE) {
        output->field.attribute = attribute.path.steps[0].name;
        *row = tail;
        output->slot = attribute.slot;
    }
    return true;
}

typedef struct {
    sxml_ir_slot slot;
    uint8_t text_register;
} projection;

typedef struct projection_view {
    const projection *projections;
    size_t projection_count;
} projection_view;

static bool compile_concat(reader row, projection_view operands, sxml_register_plan *plan) {
    const sxml_ir_atom_view arguments =
        call_arguments(row.unit, tail_value(row), SXML_BYTE_VIEW_FROM_LITERAL("concat"));
    if (arguments.atom_count == 0 || arguments.atom_count > SXML_REGISTER_MAX_PARTS) {
        return false;
    }
    for (size_t argument = 0; argument < arguments.atom_count; ++argument) {
        sxml_register_part *part = &plan->parts[argument];
        size_t index = 0;
        while (index < operands.projection_count &&
               !reads(arguments.atoms[argument], operands.projections[index].slot)) {
            ++index;
        }
        if (index < operands.projection_count) {
            part->reads_register = true;
            part->text_register = operands.projections[index].text_register;
        } else if (!string_constant(row.unit, arguments.atoms[argument], &part->literal)) {
            return false;
        }
    }
    plan->part_count = (uint8_t)arguments.atom_count;
    return true;
}

static bool compile_projection(reader row, sxml_ir_slot focus, sxml_register_plan *plan) {
    projection fields[SXML_REGISTER_MAX_TEXT];
    size_t field_count = 0;
    for (; field_count + 1 < SXML_REGISTER_MAX_TEXT; ++field_count) {
        field_binding field;
        if (!take_field(&row, focus, &field)) {
            break;
        }
        fields[field_count] = (projection){.slot = field.slot, .text_register = emit_field(plan, field.field)};
    }

    /* Coercions can follow field reads in a different order than the
       reads themselves. Concat may also reuse one of the values. */
    projection operands[SXML_REGISTER_MAX_TEXT];
    size_t operand_count = 0;
    for (; operand_count < field_count; ++operand_count) {
        reader tail = row;
        const sxml_ir_expression *binding = current(tail);
        if (binding->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
            break;
        }
        const sxml_ir_expression *value =
            sxml_ir_unit_get_expression(tail.unit, binding->let.bound_expression);
        if (value->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE) {
            break;
        }
        size_t index = 0;
        while (index < field_count && !reads(value->coercion.value, fields[index].slot)) {
            ++index;
        }
        sxml_ir_slot slot;
        if (index == field_count ||
            !take_coerce(&tail, (expected_coercion){.input = fields[index].slot,
                 .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &slot)) {
            return false;
        }
        operands[operand_count] = (projection){.slot = slot, .text_register = fields[index].text_register};
        row = tail;
    }

    return compile_concat(row, (projection_view){.projections = operands, .projection_count = operand_count},
                          plan);
}

/* A guard inside a loop over rows: it reads the row at the focus and
   jumps back to the loop's NEXT instruction when it fails. */
typedef struct row_guard {
    sxml_ir_slot focus;
    uint8_t loop;
} row_guard;

static bool compile_guard(reader *row, row_guard guard, sxml_register_plan *plan) {
    const uint8_t loop = guard.loop;
    sxml_ir_slot cast_slot, comparison_slot;
    field_binding price;
    if (!take_field(row, guard.focus, &price) || price.field.attribute.index != 0) {
        return false;
    }
    const sxml_ir_expression *cast = take_let(row, &cast_slot);
    const sxml_ir_expression *comparison = take_let(row, &comparison_slot);
    if (cast == NULL || cast->expression_kind != SXML_IR_EXPRESSION_KIND_CAST ||
        cast->cast.target_type.index != SXML_TYPE_XS_DECIMAL || !cast->cast.allows_empty ||
        !reads(cast->cast.value, price.slot) ||
        comparison == NULL || comparison->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY ||
        comparison->binary.operator != SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL ||
        !reads(comparison->binary.left_operand, cast_slot) ||
        !integer(row->unit, comparison->binary.right_operand, &plan->minimum)) {
        return false;
    }
    const sxml_ir_expression *conditional = current(*row);
    if (conditional->expression_kind != SXML_IR_EXPRESSION_KIND_CONDITIONAL ||
        !reads(conditional->conditional.condition, comparison_slot)) {
        return false;
    }
    const sxml_ir_expression *otherwise =
        sxml_ir_unit_get_expression(row->unit, conditional->conditional.else_branch);
    if (otherwise->expression_kind != SXML_IR_EXPRESSION_KIND_SEQUENCE ||
        sxml_ir_unit_get_atoms(row->unit, otherwise->sequence).atom_count != 0) {
        return false;
    }
    const uint8_t input = emit_field(plan, price.field);
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_DECIMAL_GE, .operand = input});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_JUMP_FALSE, .target = loop});
    row->expression = conditional->conditional.then_branch;
    return true;
}

static bool compile_sink(reader row, sxml_ir_slot output, sxml_register_plan *plan) {
    sxml_ir_slot newline_slot, values, separator;
    reader after_newline = row;
    const sxml_ir_expression *newline = take_let(&after_newline, &newline_slot);
    const sxml_ir_atom_view codepoints =
        call_arguments(row.unit, newline, SXML_BYTE_VIEW_FROM_LITERAL("codepoints-to-string"));
    uint64_t codepoint;
    const bool uses_lf = codepoints.atom_count == 1 && integer(row.unit, codepoints.atoms[0], &codepoint) &&
                         codepoint == 10;
    if (uses_lf) {
        row = after_newline;
    }
    if (!take_coerce(&row, (expected_coercion){.input = output,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &values) ||
        (uses_lf && !take_coerce(&row, (expected_coercion){.input = newline_slot,
                         .type = SXML_TYPE_XS_STRING, .occurrence = SXML_OCCURRENCE_ZERO_OR_ONE}, &separator))) {
        return false;
    }
    const sxml_ir_atom_view args =
        call_arguments(row.unit, tail_value(row), SXML_BYTE_VIEW_FROM_LITERAL("string-join"));
    if (args.atom_count != 2 || !reads(args.atoms[0], values)) {
        return false;
    }
    if (uses_lf) {
        plan->separator = SXML_BYTE_VIEW_FROM_LITERAL("\n");
        return reads(args.atoms[1], separator);
    }
    return string_constant(row.unit, args.atoms[1], &plan->separator);
}

static bool take_scan(reader *row, sxml_register_plan *plan, sxml_ir_slot *rows) {
    const sxml_ir_expression *entry = current(*row);
    if (entry->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return false;
    }
    const sxml_ir_expression *scan =
        sxml_ir_unit_get_expression(row->unit, entry->let.bound_expression);
    path_binding scanned;
    if (scan->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        scan->map.input.atom_kind != SXML_IR_ATOM_KIND_SLOT ||
        !take_path(row, scan->map.input.slot, &scanned)) {
        return false;
    }
    plan->path = scanned.path;
    *rows = scanned.slot;
    for (size_t step_index = 0; step_index < plan->path.count; ++step_index) {
        if (plan->path.steps[step_index].axis != SXML_AXIS_CHILD) {
            return false;
        }
    }
    return true;
}

static const sxml_ir_map *take_map(reader *row, sxml_ir_slot input, sxml_ir_slot *output) {
    const sxml_ir_expression *map = take_let(row, output);
    if (map == NULL || map->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        map->map.flags != 0 || !reads(map->map.input, input) ||
        map->map.focus.context_position.value != 0 || map->map.focus.context_size.value != 0) {
        return NULL;
    }
    return &map->map;
}

static void emit_output_loop_end(sxml_register_plan *plan, uint8_t loop) {
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_APPEND_ROW});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_JUMP, .target = loop});
    plan->instructions[loop].target = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_FINISH_TEXT});
}

static bool compile_report(reader row, sxml_register_plan *plan) {
    sxml_ir_slot rows, output;
    if (!take_scan(&row, plan, &rows)) {
        return false;
    }
    const sxml_ir_map *map = take_map(&row, rows, &output);
    if (map == NULL) {
        return false;
    }
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_PATH});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_TEXT});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT});
    reader body = {row.unit, map->body};
    if (!compile_guard(&body, (row_guard){.focus = map->focus.context_value, .loop = 2}, plan) ||
        !compile_projection(body, map->focus.context_value, plan) ||
        !compile_sink(row, output, plan)) {
        return false;
    }
    emit_output_loop_end(plan, 2);
    return true;
}

static bool codepoint_default(const sxml_ir_unit *unit) {
    const sxml_byte_view codepoint = SXML_BYTE_VIEW_FROM_LITERAL(
        "http://www.w3.org/2005/xpath-functions/collation/codepoint");
    if (unit->static_context.default_collation_uri.byte_count != 0 &&
        !sxml_byte_view_equals(unit->static_context.default_collation_uri, codepoint)) {
        return false;
    }
    for (uint32_t module = 1; module < unit->module_count; ++module) {
        const sxml_byte_view uri = unit->modules[module].static_context.default_collation_uri;
        if (uri.byte_count != 0 && !sxml_byte_view_equals(uri, codepoint)) {
            return false;
        }
    }
    return true;
}

static bool take_count(reader *row, sxml_ir_slot input, sxml_ir_slot *output) {
    const sxml_ir_expression *bound = take_let(row, output);
    const sxml_ir_atom_view args =
        call_arguments(row->unit, bound, SXML_BYTE_VIEW_FROM_LITERAL("count"));
    return args.atom_count == 1 && reads(args.atoms[0], input);
}

/* A group's key and the count of its members, each bound to a slot. */
typedef struct key_count_slots {
    sxml_ir_slot key;
    sxml_ir_slot count;
} key_count_slots;

static bool compile_count_output(reader row, key_count_slots slots, sxml_register_plan *plan) {
    sxml_ir_slot key_string, count_string;
    if (!take_coerce(&row, (expected_coercion){.input = slots.key,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &key_string) ||
        !take_coerce(&row, (expected_coercion){.input = slots.count,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &count_string)) {
        return false;
    }
    const projection operands[] = {{key_string, 0}, {count_string, 1}};
    return compile_concat(row, (projection_view){.projections = operands, .projection_count = 2}, plan);
}

/* A join's filter predicate, with the focus slots of its two inputs. */
typedef struct join_predicate {
    reader predicate;
    sxml_ir_slot buyer_row;
    sxml_ir_slot person;
} join_predicate;

static bool compile_join_predicate(join_predicate join, sxml_register_plan *plan,
                                   sxml_register_field *probe_field) {
    reader predicate = join.predicate;
    field_binding key, probe;
    if (!take_field(&predicate, join.buyer_row, &key) ||
        key.field.child.index == 0 || key.field.attribute.index == 0 ||
        !take_field(&predicate, join.person, &probe) ||
        probe.field.child.index != 0 || probe.field.attribute.index == 0) {
        return false;
    }
    plan->group_key = key.field;
    *probe_field = probe.field;
    const sxml_ir_expression *comparison = current(predicate);
    return comparison->expression_kind == SXML_IR_EXPRESSION_KIND_BINARY &&
           comparison->binary.operator == SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL &&
           reads(comparison->binary.left_operand, key.slot) &&
           reads(comparison->binary.right_operand, probe.slot);
}

/* The slot bound to a join's per-row counts. */
typedef struct join_counts {
    sxml_ir_slot counts;
    /* The binding of the counts has a single reader. */
    bool has_single_reader;
} join_counts;

static bool join_total(reader row, join_counts counts, sxml_register_plan *plan) {
    const sxml_ir_expression *conversion = current(row);
    sxml_ir_slot converted;
    if (!take_coerce(&row, (expected_coercion){.input = counts.counts,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &converted)) {
        return false;
    }
    const sxml_ir_expression *call = tail_value(row);
    sxml_ir_slot output = {0};
    if (call->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
        if (!counts.has_single_reader || !conversion->let.has_single_reader) {
            return false;
        }
        call = take_let(&row, &output);
    }
    const sxml_ir_atom_view arguments =
        call_arguments(row.unit, call, SXML_BYTE_VIEW_FROM_LITERAL("sum"));
    if (arguments.atom_count != 1 || !reads(arguments.atoms[0], converted)) {
        return false;
    }
    if (output.value != 0) {
        plan->result_slot = output;
        plan->continuation = row.expression;
    }
    return true;
}

static bool compile_join(reader row, sxml_register_plan *plan) {
    sxml_ir_slot rows, output;
    if (!codepoint_default(row.unit) || !take_scan(&row, plan, &rows)) {
        return false;
    }
    const sxml_ir_expression *binding = current(row);
    const sxml_ir_map *people = take_map(&row, rows, &output);
    const bool total = people != NULL &&
        join_total(row, (join_counts){.counts = output, .has_single_reader = binding->let.has_single_reader}, plan);
    if (people == NULL || (!total && !compile_sink(row, output, plan))) {
        return false;
    }
    reader person = {row.unit, people->body};
    sxml_ir_slot matches;
    const sxml_ir_expression *filter = take_let(&person, &matches);
    sxml_register_field probe;
    if (filter == NULL || filter->expression_kind != SXML_IR_EXPRESSION_KIND_FILTER ||
        filter->filter.input.atom_kind != SXML_IR_ATOM_KIND_SLOT ||
        filter->filter.focus.context_position.value != 0 ||
        filter->filter.focus.context_size.value != 0 ||
        !compile_join_predicate((join_predicate){.predicate = {row.unit, filter->filter.predicate},
            .buyer_row = filter->filter.focus.context_value, .person = people->focus.context_value},
            plan, &probe)) {
        return false;
    }
    if (total) {
        const sxml_ir_atom_view args =
            call_arguments(row.unit, tail_value(person), SXML_BYTE_VIEW_FROM_LITERAL("count"));
        if (args.atom_count != 1 || !reads(args.atoms[0], matches)) {
            return false;
        }
    } else {
        field_binding projected;
        sxml_ir_slot count;
        if (!take_field(&person, people->focus.context_value, &projected) ||
            projected.field.child.index != probe.child.index ||
            projected.field.attribute.index != probe.attribute.index ||
            !take_count(&person, matches, &count) ||
            !compile_count_output(person, (key_count_slots){.key = projected.slot, .count = count}, plan)) {
            return false;
        }
    }
    plan->input_rows = filter->filter.input;
    const uint8_t build = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_BUILD_JOIN_COUNTS});
    emit(plan, (sxml_register_instruction){
        .opcode = total ? SXML_REGISTER_OPEN_REDUCTION : SXML_REGISTER_OPEN_TEXT});
    const uint8_t loop = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT});
    const uint8_t field = emit_field(plan, probe);
    plan->instructions[build].operand = field;
    if (total) {
        plan->reduction = SXML_REGISTER_COUNT;
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_TALLY_JOIN, .operand = field,
                                               .target = loop});
        plan->instructions[loop].target = plan->instruction_count;
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_FINISH_REDUCTION});
    } else {
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_LOOKUP_COUNT, .operand = field,
                                               .target = 1});
        emit_output_loop_end(plan, loop);
    }
    return true;
}

/* A lookup of a numbered member of the array in the input slot. */
typedef struct member_lookup {
    sxml_ir_slot input;
    uint64_t member;
} member_lookup;

static bool take_lookup(reader *row, member_lookup expected, sxml_ir_slot *output) {
    const sxml_ir_expression *lookup = take_let(row, output);
    uint64_t key;
    return lookup != NULL && lookup->expression_kind == SXML_IR_EXPRESSION_KIND_LOOKUP &&
           reads(lookup->lookup.value, expected.input) && integer(row->unit, lookup->lookup.key, &key) &&
           key == expected.member;
}

static bool pair(reader row, sxml_ir_slot first, sxml_ir_slot second) {
    const sxml_ir_expression *array = current(row);
    if (array->expression_kind != SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR ||
        array->array_constructor.array_form != SXML_IR_ARRAY_FORM_SQUARE) {
        return false;
    }
    const sxml_ir_atom_view members = sxml_ir_unit_get_atoms(row.unit, array->array_constructor.members);
    return members.atom_count == 2 && reads(members.atoms[0], first) && reads(members.atoms[1], second);
}

static bool group_input(reader row, sxml_ir_slot focus, sxml_register_field *field) {
    sxml_ir_slot input, string, key;
    field_binding raw;
    if (!take_field(&row, focus, &raw)) {
        return false;
    }
    *field = raw.field;
    if (!take_coerce(&row, (expected_coercion){.input = raw.slot,
             .type = SXML_TYPE_ITEM, .occurrence = SXML_OCCURRENCE_ZERO_OR_ONE}, &input)) {
        return false;
    }
    const sxml_ir_expression *bound = take_let(&row, &string);
    const sxml_ir_atom_view args =
        call_arguments(row.unit, bound, SXML_BYTE_VIEW_FROM_LITERAL("string"));
    const sxml_ir_expression *coerce = take_let(&row, &key);
    return args.atom_count == 1 && reads(args.atoms[0], input) && coerce != NULL &&
           coerce->expression_kind == SXML_IR_EXPRESSION_KIND_COERCE &&
           reads(coerce->coercion.value, string) &&
           coerce->coercion.role == SXML_IR_COERCION_ROLE_VARIABLE &&
           coerce->coercion.sequence_type.item_type.index == SXML_TYPE_XS_ANY_ATOMIC_TYPE &&
           coerce->coercion.sequence_type.occurrence == SXML_OCCURRENCE_ZERO_OR_ONE &&
           pair(row, focus, key);
}

static sxml_ir_atom single_sequence_member(const sxml_ir_unit *unit,
                                          const sxml_ir_expression *expression) {
    if (expression != NULL && expression->expression_kind == SXML_IR_EXPRESSION_KIND_SEQUENCE) {
        const sxml_ir_atom_view parts = sxml_ir_unit_get_atoms(unit, expression->sequence);
        if (parts.atom_count == 1) {
            return parts.atoms[0];
        }
    }
    return (sxml_ir_atom){0};
}

static bool take_group_call(reader *row, sxml_ir_slot tuples, sxml_ir_slot *groups) {
    sxml_ir_slot keys, collations;
    const sxml_ir_expression *key = take_let(row, &keys);
    const sxml_ir_expression *collation = take_let(row, &collations);
    uint64_t column;
    sxml_byte_view collation_name;
    if (!integer(row->unit, single_sequence_member(row->unit, key), &column) || column != 2 ||
        !string_constant(row->unit, single_sequence_member(row->unit, collation), &collation_name) ||
        collation_name.byte_count != 0) {
        return false;
    }
    const sxml_ir_expression *call = take_let(row, groups);
    if (call == NULL || call->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
        call->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE ||
        call->static_call.target.native_function != &sxml_xquery_group_by_function) {
        return false;
    }
    const sxml_ir_atom_view args = sxml_ir_unit_get_atoms(row->unit, call->static_call.arguments);
    return args.atom_count == 3 && reads(args.atoms[0], tuples) &&
           reads(args.atoms[1], keys) && reads(args.atoms[2], collations);
}

static bool take_group_sort(reader *row, sxml_ir_slot input, sxml_ir_slot *sorted) {
    const sxml_ir_expression *sort = take_let(row, sorted);
    if (sort == NULL || sort->expression_kind != SXML_IR_EXPRESSION_KIND_SORT ||
        !reads(sort->sort.input, input) || sort->sort.keys.sort_key_count != 1) {
        return false;
    }
    const sxml_ir_sort_key_view keys = sxml_ir_unit_get_sort_keys(row->unit, sort->sort.keys);
    if (keys.sort_key_count != 1) {
        return false;
    }
    const sxml_ir_sort_key *key = keys.sort_keys;
    if (key->direction != SXML_IR_SORT_DIRECTION_ASCENDING ||
        key->order.atom_kind != SXML_IR_ATOM_KIND_NONE || key->is_composite) {
        return false;
    }
    sxml_byte_view collation;
    if (key->collation.atom_kind != SXML_IR_ATOM_KIND_NONE &&
        (!string_constant(row->unit, key->collation, &collation) || collation.byte_count != 0)) {
        return false;
    }
    reader read_key = {row->unit, key->key};
    sxml_ir_slot member, group_key;
    const sxml_ir_slot focus = sort->sort.focus.context_value;
    return take_lookup(&read_key, (member_lookup){.input = focus, .member = 1}, &member) &&
           take_lookup(&read_key, (member_lookup){.input = focus, .member = 2}, &group_key) &&
           current(read_key)->expression_kind == SXML_IR_EXPRESSION_KIND_ATOM &&
           reads(current(read_key)->atom, group_key);
}

/* A filter at the end of a child path can feed grouping directly.
   The path's intervening document-order steps have disjoint origins. */
static bool take_group_filtered_scan(reader *row, sxml_register_plan *plan, sxml_ir_slot *rows) {
    sxml_ir_slot selected;
    const sxml_ir_expression *outer = current(*row);
    const sxml_ir_expression *bound = take_let(row, &selected);
    if (bound == NULL || !take_order(row, selected, rows)) {
        return false;
    }
    reader path = {row->unit, outer->let.bound_expression};
    const sxml_ir_expression *first = current(path);
    if (first->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return false;
    }
    const sxml_ir_expression *initial = sxml_ir_unit_get_expression(row->unit, first->let.bound_expression);
    if (initial->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        initial->map.input.atom_kind != SXML_IR_ATOM_KIND_SLOT) {
        return false;
    }
    plan->path = (sxml_forward_path){.input = initial->map.input};
    sxml_ir_slot origin = initial->map.input.slot;
    while (plan->path.count < SXML_FORWARD_PATH_MAX_STEPS) {
        const sxml_ir_expression *binding = current(path);
        sxml_ir_slot slot;
        const sxml_ir_expression *step = take_let(&path, &slot);
        if (step == NULL) {
            return false;
        }
        const sxml_ir_attribute_lookup *lookup = step->attribute_lookup;
        if (lookup != NULL) {
            const sxml_ir_expression *tail = current(path);
            if (lookup->selects_descendants || !reads(lookup->input, origin) ||
                !string_constant(row->unit, lookup->probe, &plan->indexed_value) ||
                tail->expression_kind != SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER ||
                !reads(tail->document_order.input, slot)) {
                return false;
            }
            plan->path.steps[plan->path.count++] = (sxml_forward_path_step){
                .axis = SXML_AXIS_CHILD, .name = lookup->element_name};
            plan->indexed_attribute = lookup->attribute_name;
            return true;
        }
        sxml_forward_path segment;
        if (!sxml_ir_describe_forward_path(row->unit,
                 (sxml_forward_path_expression){.expression = binding->let.bound_expression, .input = origin},
                 &segment) ||
            segment.count >= SXML_FORWARD_PATH_MAX_STEPS - plan->path.count) {
            return false;
        }
        for (size_t step_index = 0; step_index < segment.count; ++step_index) {
            if (segment.steps[step_index].axis != SXML_AXIS_CHILD) {
                return false;
            }
            plan->path.steps[plan->path.count++] = segment.steps[step_index];
        }
        origin = slot;
        reader next = path;
        sxml_ir_slot ordered;
        if (take_order(&next, slot, &ordered)) {
            origin = ordered;
            path = next;
        }
    }
    return false;
}

/* A group's members and key, each bound to a slot. */
typedef struct group_slots {
    sxml_ir_slot members;
    sxml_ir_slot key;
} group_slots;

static bool compile_group_render(reader row, group_slots group, sxml_register_plan *plan) {
    const sxml_ir_slot members = group.members;
    const sxml_ir_slot key = group.key;
    reader tail = row;
    sxml_ir_slot count;
    if (take_count(&tail, members, &count)) {
        return compile_count_output(tail, (key_count_slots){.key = key, .count = count}, plan);
    }
    sxml_ir_slot prefix;
    const sxml_ir_expression *label = take_let(&row, &prefix);
    sxml_byte_view separator;
    if (label == NULL || label->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY ||
        label->binary.operator != SXML_IR_BINARY_OPERATOR_CONCATENATE ||
        !reads(label->binary.left_operand, key) ||
        !string_constant(row.unit, label->binary.right_operand, &separator) ||
        !take_count(&row, members, &count)) {
        return false;
    }
    const sxml_ir_expression *output = tail_value(row);
    if (output->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY ||
        output->binary.operator != SXML_IR_BINARY_OPERATOR_CONCATENATE ||
        !reads(output->binary.left_operand, prefix) || !reads(output->binary.right_operand, count)) {
        return false;
    }
    plan->parts[0] = (sxml_register_part){.reads_register = true, .text_register = 0};
    plan->parts[1] = (sxml_register_part){.literal = separator};
    plan->parts[2] = (sxml_register_part){.reads_register = true, .text_register = 1};
    plan->part_count = 3;
    return true;
}

static bool compile_child_attribute_checks(reader row, sxml_ir_slot input,
                                           sxml_register_plan *plan) {
    while (plan->field_count < SXML_REGISTER_MAX_TEXT) {
        sxml_ir_slot next = {0};
        const sxml_ir_expression *filter = current(row);
        if (filter->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
            filter = take_let(&row, &next);
        }
        if (filter == NULL || filter->expression_kind != SXML_IR_EXPRESSION_KIND_FILTER ||
            filter->deferred_input.value != 0 ||
            !reads(filter->filter.input, input)) {
            return false;
        }
        reader predicate = {row.unit, filter->filter.predicate};
        const uint8_t index = plan->field_count;
        field_binding checked;
        if (!take_field(&predicate, filter->filter.focus.context_value, &checked)) {
            return false;
        }
        plan->fields[index] = checked.field;
        if (checked.field.child.index != 0 || checked.field.attribute.index == 0) {
            return false;
        }
        const sxml_ir_slot key = checked.slot;
        const sxml_ir_expression *equals = tail_value(predicate);
        if (equals->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY ||
            equals->binary.operator != SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL) {
            return false;
        }
        const sxml_ir_atom left = equals->binary.left_operand;
        const sxml_ir_atom right = equals->binary.right_operand;
        if ((!reads(left, key) || !string_constant(row.unit, right, &plan->parts[index].literal)) &&
            (!reads(right, key) || !string_constant(row.unit, left, &plan->parts[index].literal))) {
            return false;
        }
        ++plan->field_count;
        if (next.value == 0) {
            return true;
        }
        input = next;
    }
    return false;
}

/* A bounded filter over a named path with an existential child predicate.
   Runtime can stop at the bound when the raw XML tree proves that no
   later attribute could require a typed comparison. */
static bool compile_child_witness_prefix(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *first = current(row);
    if (first->expression_kind != SXML_IR_EXPRESSION_KIND_LET || first->let.is_content) {
        return false;
    }
    const sxml_ir_expression *step = sxml_ir_unit_get_expression(row.unit, first->let.bound_expression);
    if (step->expression_kind != SXML_IR_EXPRESSION_KIND_STEP ||
        step->step.origin.atom_kind != SXML_IR_ATOM_KIND_SLOT) {
        return false;
    }
    const sxml_ir_slot rows = first->let.variable;
    if (!sxml_ir_describe_forward_path(row.unit,
             (sxml_forward_path_expression){.expression = first->let.bound_expression,
                                            .input = step->step.origin.slot},
             &plan->path) ||
        plan->path.count != 1 || plan->path.steps[0].axis != SXML_AXIS_CHILD ||
        plan->path.steps[0].name.index == 0) {
        return false;
    }
    row.expression = first->let.body;
    const sxml_ir_expression *binding = current(row);
    if (binding->expression_kind != SXML_IR_EXPRESSION_KIND_LET ||
        binding->let.is_deferred || binding->let.is_content) {
        return false;
    }
    const sxml_ir_expression *filter = sxml_ir_unit_get_expression(row.unit, binding->let.bound_expression);
    const sxml_ir_slot filtered = binding->let.variable;
    row.expression = binding->let.body;
    const sxml_ir_expression *prefix = tail_value(row);
    const uint32_t deferred = first->let.is_deferred ? rows.value : 0;
    if (filter->expression_kind != SXML_IR_EXPRESSION_KIND_FILTER ||
        filter->deferred_input.value != deferred || filter->item_demand != 0 ||
        !reads(filter->filter.input, rows) ||
        prefix->expression_kind != SXML_IR_EXPRESSION_KIND_FILTER ||
        prefix->deferred_input.value != 0 || !reads(prefix->filter.input, filtered) ||
        prefix->filter.focus.context_position.value == 0) {
        return false;
    }
    reader bound = {row.unit, prefix->filter.predicate};
    const sxml_ir_expression *limit = tail_value(bound);
    if (limit->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY ||
        limit->binary.operator != SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL ||
        !reads(limit->binary.left_operand, prefix->filter.focus.context_position) ||
        !integer(row.unit, limit->binary.right_operand, &plan->minimum) ||
        plan->minimum == 0 || plan->minimum > SXML_REGISTER_MAX_WITNESS_PREFIX) {
        return false;
    }
    if (prefix->item_demand != 0 && prefix->item_demand < plan->minimum) {
        plan->minimum = prefix->item_demand;
    }
    reader witness = {row.unit, filter->filter.predicate};
    path_binding children;
    if (!take_path(&witness, filter->filter.focus.context_value, &children) ||
        children.path.count != 1 || children.path.steps[0].axis != SXML_AXIS_CHILD ||
        children.path.steps[0].name.index == 0 ||
        !compile_child_attribute_checks(witness, children.slot, plan) || !codepoint_default(row.unit)) {
        return false;
    }
    plan->indexed_element = children.path.steps[0].name;
    plan->part_count = plan->field_count;
    plan->reduction = SXML_REGISTER_FILTERED_PREFIX;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_CHILD_WITNESS_PREFIX});
    return true;
}

static bool compile_child_count_report(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *first = current(row);
    if (first->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return false;
    }
    const sxml_ir_expression *map = sxml_ir_unit_get_expression(row.unit, first->let.bound_expression);
    if (map->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        map->map.input.atom_kind != SXML_IR_ATOM_KIND_SLOT) {
        return false;
    }
    const sxml_ir_slot origin = map->map.input.slot;
    sxml_ir_slot strings[SXML_REGISTER_MAX_TEXT];
    while (plan->field_count < SXML_REGISTER_MAX_TEXT) {
        reader group = row;
        path_binding nodes;
        sxml_ir_slot count, string;
        if (!take_path(&group, origin, &nodes) || nodes.path.count != 1 ||
            nodes.path.steps[0].axis != SXML_AXIS_CHILD || nodes.path.steps[0].name.index == 0) {
            break;
        }
        if (!take_count(&group, nodes.slot, &count)) {
            return false;
        }
        const sxml_ir_expression *label = take_let(&group, &string);
        sxml_byte_view prefix;
        if (label == NULL || label->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY ||
            label->binary.operator != SXML_IR_BINARY_OPERATOR_CONCATENATE ||
            !reads(label->binary.right_operand, count) ||
            !string_constant(row.unit, label->binary.left_operand, &prefix)) {
            return false;
        }
        const uint8_t field = plan->field_count++;
        plan->fields[field].child = nodes.path.steps[0].name;
        plan->parts[field].literal = prefix;
        strings[field] = string;
        row = group;
    }
    sxml_ir_slot sequence;
    const sxml_ir_expression *list = take_let(&row, &sequence);
    if (plan->field_count < 2 || list == NULL || list->expression_kind != SXML_IR_EXPRESSION_KIND_SEQUENCE) {
        return false;
    }
    const sxml_ir_atom_view values = sxml_ir_unit_get_atoms(row.unit, list->sequence);
    if (values.atom_count != plan->field_count || !compile_sink(row, sequence, plan)) {
        return false;
    }
    for (uint8_t field = 0; field < plan->field_count; ++field) {
        if (!reads(values.atoms[field], strings[field])) {
            return false;
        }
    }
    plan->path.input = map->map.input;
    plan->part_count = plan->field_count;
    plan->reduction = SXML_REGISTER_CHILD_COUNT_REPORT;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_REPORT_CHILD_COUNTS});
    return true;
}

static bool compile_group(reader row, sxml_register_plan *plan) {
    sxml_ir_slot rows, tuples, groups, paired, sorted, output;
    if (!codepoint_default(row.unit)) {
        return false;
    }
    reader scan = row;
    if (!take_scan(&scan, plan, &rows)) {
        scan = row;
        if (!take_group_filtered_scan(&scan, plan, &rows)) {
            return false;
        }
    }
    row = scan;
    const sxml_ir_map *input = take_map(&row, rows, &tuples);
    if (input == NULL || !group_input((reader){row.unit, input->body},
            input->focus.context_value, &plan->group_key) || !take_group_call(&row, tuples, &groups)) {
        return false;
    }
    const sxml_ir_map *mapping = take_map(&row, groups, &paired);
    if (mapping == NULL) {
        return false;
    }
    reader remap = {row.unit, mapping->body};
    sxml_ir_slot members, key;
    const sxml_ir_slot focus = mapping->focus.context_value;
    if (!take_lookup(&remap, (member_lookup){.input = focus, .member = 1}, &members) ||
        !take_lookup(&remap, (member_lookup){.input = focus, .member = 2}, &key) ||
        !pair(remap, members, key) || !take_group_sort(&row, paired, &sorted)) {
        return false;
    }
    const sxml_ir_map *results = take_map(&row, sorted, &output);
    if (results == NULL || !compile_sink(row, output, plan)) {
        return false;
    }
    reader render = {row.unit, results->body};
    const sxml_ir_slot group = results->focus.context_value;
    if (!take_lookup(&render, (member_lookup){.input = group, .member = 1}, &members) ||
        !take_lookup(&render, (member_lookup){.input = group, .member = 2}, &key) ||
        !compile_group_render(render, (group_slots){.members = members, .key = key}, plan)) {
        return false;
    }
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_PATH});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_TEXT});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_HASH});
    const uint8_t scan_loop = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT});
    if (plan->indexed_attribute.index != 0) {
        const uint8_t text = emit_field(plan, (sxml_register_field){.attribute = plan->indexed_attribute});
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_TEXT_EQUALS, .operand = text});
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_JUMP_FALSE, .target = scan_loop});
    }
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_HASH_COUNT});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_JUMP, .target = scan_loop});
    plan->instructions[scan_loop].target = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_SORT_KEYS});
    const uint8_t loop = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT_KEY});
    emit_output_loop_end(plan, loop);
    return true;
}

/* A call that may reduce the sequence in the input slot. */
typedef struct reduction_candidate {
    const sxml_ir_expression *call;
    sxml_ir_slot input;
} reduction_candidate;

static bool reduction_call(const sxml_ir_unit *unit, reduction_candidate candidate,
                           sxml_register_reduction *reduction) {
    const char *names[] = {"count", "exists", "empty"};
    for (size_t name_index = 0; name_index < sizeof(names) / sizeof(*names); ++name_index) {
        const sxml_ir_atom_view call = call_arguments(
            unit, candidate.call, sxml_byte_view_from_c_string(names[name_index]));
        if (call.atom_count == 1 && reads(call.atoms[0], candidate.input)) {
            *reduction = (sxml_register_reduction)name_index;
            return true;
        }
    }
    return false;
}

static bool reduction_of(reader row, sxml_ir_slot input, sxml_register_reduction *reduction) {
    return reduction_call(row.unit, (reduction_candidate){.call = tail_value(row), .input = input}, reduction);
}

/* Each outer row owns the descendants selected by a child-only path.
   The simple map concatenates those results without deduplicating them. */
static bool compile_nested_reduction(reader row, sxml_register_plan *plan) {
    sxml_ir_slot outer, selected;
    if (!take_scan(&row, plan, &outer)) {
        return false;
    }
    const sxml_ir_map *map = take_map(&row, outer, &selected);
    if (map == NULL || !reduction_of(row, selected, &plan->reduction) ||
        !sxml_ir_describe_forward_path(row.unit,
             (sxml_forward_path_expression){.expression = map->body, .input = map->focus.context_value},
             &plan->inner_path)) {
        return false;
    }
    for (size_t step_index = 0; step_index < plan->inner_path.count; ++step_index) {
        if (plan->inner_path.steps[step_index].axis != SXML_AXIS_CHILD) {
            return false;
        }
    }
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_PATH});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_REDUCTION});
    const uint8_t outer_loop = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_PATH, .operand = 1});
    const uint8_t inner_loop = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT, .operand = 1, .target = outer_loop,
                                           .row = 1});
    const uint8_t tally = plan->instruction_count;
    const uint8_t finish = tally + 1;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_TALLY,
        .target = plan->reduction == SXML_REGISTER_COUNT ? inner_loop : finish, .row = 1});
    plan->instructions[outer_loop].target = finish;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_FINISH_REDUCTION});
    return true;
}

static bool compile_reduction(reader row, sxml_register_plan *plan) {
    sxml_ir_slot rows;
    if (!take_scan(&row, plan, &rows)) {
        return false;
    }
    reader filter_body = {0};
    sxml_ir_slot focus = {0};
    if (!reduction_of(row, rows, &plan->reduction)) {
        sxml_ir_slot filtered;
        const sxml_ir_map *filter = take_map(&row, rows, &filtered);
        if (filter == NULL || !reduction_of(row, filtered, &plan->reduction)) {
            return false;
        }
        filter_body = (reader){row.unit, filter->body};
        focus = filter->focus.context_value;
    }
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_PATH});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_REDUCTION});
    const uint8_t loop = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT});
    if (filter_body.unit != NULL &&
        (!compile_guard(&filter_body, (row_guard){.focus = focus, .loop = loop}, plan) ||
         current(filter_body)->expression_kind != SXML_IR_EXPRESSION_KIND_ATOM ||
         !reads(current(filter_body)->atom, focus))) {
        return false;
    }
    const uint8_t finish = plan->instruction_count + 1;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_TALLY,
        .target = plan->reduction == SXML_REGISTER_COUNT ? loop : finish});
    plan->instructions[loop].target = finish;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_FINISH_REDUCTION});
    return true;
}

/* Use the existing attribute-predicate proof. This matcher accounts for
   the path before the predicate and its sole scalar consumer. */
static bool compile_attribute_reduction(reader row, sxml_register_plan *plan) {
    if (!codepoint_default(row.unit)) {
        return false;
    }
    sxml_ir_slot selected, ordered;
    const sxml_ir_expression *outer = current(row);
    const sxml_ir_expression *path = take_let(&row, &selected);
    if (path == NULL || path->expression_kind != SXML_IR_EXPRESSION_KIND_LET ||
        !take_order(&row, selected, &ordered) || !reduction_of(row, ordered, &plan->reduction)) {
        return false;
    }
    reader prefix = {row.unit, outer->let.bound_expression};
    const sxml_ir_expression *first =
        sxml_ir_unit_get_expression(row.unit, path->let.bound_expression);
    if (first->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        first->map.input.atom_kind != SXML_IR_ATOM_KIND_SLOT) {
        return false;
    }
    sxml_ir_slot source = first->map.input.slot;
    plan->path.input = first->map.input;
    while (plan->path.count < SXML_FORWARD_PATH_MAX_STEPS) {
        reader tail = prefix;
        path_binding step;
        const sxml_ir_expression *binding = current(tail);
        if (binding->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
            return false;
        }
        const sxml_ir_expression *value =
            sxml_ir_unit_get_expression(tail.unit, binding->let.bound_expression);
        if (value->attribute_lookup != NULL) {
            const sxml_ir_attribute_lookup *lookup = value->attribute_lookup;
            sxml_ir_slot matched;
            if (lookup->selects_descendants || plan->path.count == 0 || !reads(lookup->input, source) ||
                !string_constant(row.unit, lookup->probe, &plan->indexed_value) ||
                take_let(&tail, &matched) == NULL ||
                current(tail)->expression_kind != SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER ||
                !reads(current(tail)->document_order.input, matched)) {
                return false;
            }
            plan->indexed_element = lookup->element_name;
            plan->indexed_attribute = lookup->attribute_name;
            emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_PATH});
            emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_REDUCTION});
            emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT, .target = 5});
            emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_ATTRIBUTE_TALLY, .target = 5});
            emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_JUMP, .target = 2});
            emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_FINISH_REDUCTION});
            return true;
        }
        if (!take_path(&tail, source, &step)) {
            /* The first child map can be consumed without DOCUMENT_ORDER
               before the second child step. A singleton root makes it ordered. */
            tail = prefix;
            if (plan->path.count != 0 || take_let(&tail, &step.slot) == NULL ||
                !sxml_ir_describe_forward_path(row.unit,
                     (sxml_forward_path_expression){.expression = binding->let.bound_expression,
                                                    .input = source},
                     &step.path)) {
                return false;
            }
        }
        if (step.path.count != 1 || step.path.steps[0].axis != SXML_AXIS_CHILD) {
            return false;
        }
        plan->path.steps[plan->path.count++] = step.path.steps[0];
        source = step.slot;
        prefix = tail;
    }
    return false;
}

/* A binary expression in a map body, and the map's focus slot. */
typedef struct focused_binary {
    const sxml_ir_binary *binary;
    sxml_ir_slot focus;
} focused_binary;

/* Fills an INTEGER_BINARY instruction: the operand is the arithmetic
   operator, and the target says which side takes the constant operand
   (0 right, 1 left, 2 neither: the focus is on both sides). */
static bool integer_binary_instruction(focused_binary expression, sxml_register_plan *plan,
                                       sxml_register_instruction *instruction) {
    const sxml_ir_binary *binary = expression.binary;
    *instruction = (sxml_register_instruction){.opcode = SXML_REGISTER_INTEGER_BINARY};
    switch ((unsigned)binary->operator) {
    case SXML_IR_BINARY_OPERATOR_ADD: instruction->operand = SXML_ARITHMETIC_OPERATOR_ADD; break;
    case SXML_IR_BINARY_OPERATOR_SUBTRACT: instruction->operand = SXML_ARITHMETIC_OPERATOR_SUBTRACT; break;
    case SXML_IR_BINARY_OPERATOR_MULTIPLY: instruction->operand = SXML_ARITHMETIC_OPERATOR_MULTIPLY; break;
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
        instruction->operand = SXML_ARITHMETIC_OPERATOR_INTEGER_DIVIDE;
        break;
    case SXML_IR_BINARY_OPERATOR_MODULO: instruction->operand = SXML_ARITHMETIC_OPERATOR_MODULO; break;
    default: return false;
    }
    const bool left = reads(binary->left_operand, expression.focus);
    const bool right = reads(binary->right_operand, expression.focus);
    if (!left && !right) {
        return false;
    }
    instruction->target = left ? (right ? 2 : 0) : 1;
    if (left != right) {
        plan->integer_operand = left ? binary->right_operand : binary->left_operand;
    }
    return true;
}

/* A pure per-item numeric producer feeding a single sum. The integer
   instructions are guarded at run time, with the original region kept. */
static bool compile_integer_sum(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *producer_binding = current(row);
    sxml_ir_slot mapped;
    const sxml_ir_expression *producer = take_let(&row, &mapped);
    if (producer == NULL || producer->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        producer->map.flags != 0 || producer->item_demand != 0 ||
        producer->map.focus.context_size.value != 0) {
        return false;
    }
    const sxml_ir_expression *coercion_binding = current(row);
    sxml_ir_slot converted;
    if (!take_coerce(&row, (expected_coercion){.input = mapped,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &converted)) {
        return false;
    }
    const sxml_ir_expression *call = tail_value(row);
    if (call->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
        if (!producer_binding->let.has_single_reader || !coercion_binding->let.has_single_reader) {
            return false;
        }
        call = take_let(&row, &plan->result_slot);
        plan->continuation = row.expression;
    }
    const sxml_ir_atom_view sum =
        call_arguments(row.unit, call, SXML_BYTE_VIEW_FROM_LITERAL("sum"));
    if (sum.atom_count != 1 || !reads(sum.atoms[0], converted)) {
        return false;
    }
    const sxml_ir_slot focus = producer->map.focus.context_value;
    const sxml_ir_expression *output = sxml_ir_unit_get_expression(row.unit, producer->map.body);
    if (output->deferred_input.value != 0) {
        return false;
    }
    sxml_register_instruction projection = {.opcode = SXML_REGISTER_CAST_INTEGER};
    sxml_register_instruction binary_projection;
    if (producer->map.focus.context_position.value == 0 &&
        output->expression_kind == SXML_IR_EXPRESSION_KIND_BINARY &&
        integer_binary_instruction((focused_binary){.binary = &output->binary, .focus = focus}, plan,
                                   &binary_projection)) {
        projection = binary_projection;
    } else if (producer->map.focus.context_position.value != 0 ||
               output->expression_kind != SXML_IR_EXPRESSION_KIND_CAST ||
               output->cast.target_type.index != SXML_TYPE_XS_INTEGER ||
               !reads(output->cast.value, focus)) {
        if (output->expression_kind != SXML_IR_EXPRESSION_KIND_LET &&
            output->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY) {
            return false;
        }
        plan->reduction = SXML_REGISTER_SUM;
        plan->input_rows = producer->map.input;
        plan->scalar_body = producer->map.body;
        plan->scalar_focus = producer->map.focus;
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_SUM_POLYNOMIAL});
        return true;
    }
    plan->reduction = SXML_REGISTER_SUM;
    plan->input_rows = producer->map.input;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_VALUES});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_REDUCTION});
    const uint8_t affine = plan->instruction_count;
    if (projection.opcode == SXML_REGISTER_INTEGER_BINARY &&
        (projection.operand == SXML_ARITHMETIC_OPERATOR_ADD ||
         projection.operand == SXML_ARITHMETIC_OPERATOR_SUBTRACT ||
         (projection.operand == SXML_ARITHMETIC_OPERATOR_MULTIPLY && projection.target != 2))) {
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_AFFINE_SUM});
    }
    const uint8_t loop = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT_VALUE});
    const uint8_t projection_index = plan->instruction_count;
    emit(plan, projection);
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_ADD_INTEGER, .target = loop});
    const uint8_t finish = plan->instruction_count;
    plan->instructions[loop].target = finish;
    if (affine != loop) {
        plan->instructions[affine].operand = projection_index;
        plan->instructions[affine].target = finish;
    }
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_FINISH_REDUCTION});
    return true;
}

static bool compile_path_integer_sum(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *outer = current(row);
    if (outer->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return false;
    }
    const sxml_ir_expression *bound = sxml_ir_unit_get_expression(row.unit, outer->let.bound_expression);
    if (bound->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
        bound->map.input.atom_kind != SXML_IR_ATOM_KIND_SLOT) {
        return false;
    }
    path_binding selected;
    if (!take_path(&row, bound->map.input.slot, &selected) ||
        !compile_integer_sum(row, plan) || plan->scalar_body.value != 0 ||
        !reads(plan->input_rows, selected.slot)) {
        return false;
    }
    if (plan->continuation.value != 0) {
        const sxml_ir_expression *ordered = sxml_ir_unit_get_expression(row.unit, outer->let.body);
        if (!outer->let.has_single_reader || !ordered->let.has_single_reader) {
            return false;
        }
    }
    plan->path = selected.path;
    plan->input_rows = (sxml_ir_atom){0};
    return true;
}

static bool is_wildcard_lookup(const sxml_ir_expression *expression, sxml_ir_slot array) {
    return expression != NULL && expression->expression_kind == SXML_IR_EXPRESSION_KIND_LOOKUP &&
           expression->item_demand == 0 && expression->deferred_input.value == 0 &&
           expression->lookup.key.atom_kind == SXML_IR_ATOM_KIND_NONE &&
           reads(expression->lookup.value, array);
}

static bool is_true_literal(reader row) {
    const sxml_ir_expression *expression = current(row);
    if (expression->expression_kind != SXML_IR_EXPRESSION_KIND_ATOM ||
        expression->atom.atom_kind != SXML_IR_ATOM_KIND_CONSTANT) {
        return false;
    }
    const sxml_item item = sxml_ir_unit_get_constant(row.unit, expression->atom.constant).content;
    sxml_atomic_datum datum;
    return item.representation == SXML_ITEM_REPRESENTATION_BOOLEAN &&
           sxml_atomic_item_get_datum(item, &datum) == SXML_STATUS_OK &&
           datum.datum_details.boolean;
}

static bool is_empty_expression(const sxml_ir_expression *expression) {
    return expression->expression_kind == SXML_IR_EXPRESSION_KIND_SEQUENCE &&
           expression->sequence.atom_count == 0;
}

/* Find a focus-independent map operand hoisted before a member filter.
   The witness prevents reading it when the lookup supplies no items. */
static bool describe_membership(reader row, sxml_ir_slot members, sxml_register_plan *plan) {
    sxml_ir_slot witness, map_slot;
    const sxml_ir_expression *some = take_let(&row, &witness);
    if (some == NULL || some->expression_kind != SXML_IR_EXPRESSION_KIND_QUANTIFIED ||
        some->quantified.quantifier != SXML_IR_QUANTIFIER_SOME ||
        !reads(some->quantified.input, members) ||
        !is_true_literal((reader){row.unit, some->quantified.condition})) {
        return false;
    }
    const sxml_ir_expression *guard = take_let(&row, &map_slot);
    if (guard == NULL || guard->expression_kind != SXML_IR_EXPRESSION_KIND_CONDITIONAL ||
        !reads(guard->conditional.condition, witness) ||
        !is_empty_expression(sxml_ir_unit_get_expression(row.unit, guard->conditional.else_branch))) {
        return false;
    }
    const sxml_ir_expression *coerce =
        sxml_ir_unit_get_expression(row.unit, guard->conditional.then_branch);
    if (coerce->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE ||
        coerce->deferred_input.value != 0 ||
        coerce->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
        coerce->coercion.sequence_type.item_type.index != SXML_TYPE_MAP ||
        coerce->coercion.sequence_type.occurrence != SXML_OCCURRENCE_EXACTLY_ONE) {
        return false;
    }
    const sxml_ir_expression *selection = tail_value(row);
    if (selection->expression_kind != SXML_IR_EXPRESSION_KIND_MAP || selection->item_demand != 0 ||
        selection->deferred_input.value != 0 || !reads(selection->map.input, members) ||
        selection->map.flags != 0 || selection->map.focus.context_position.value != 0 ||
        selection->map.focus.context_size.value != 0) {
        return false;
    }
    const sxml_ir_slot focus = selection->map.focus.context_value;
    row.expression = selection->map.body;
    sxml_ir_slot key, condition;
    if (!take_coerce(&row, (expected_coercion){.input = focus,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}, &key)) {
        return false;
    }
    const sxml_ir_atom_view lookup = call_arguments(row.unit, take_let(&row, &condition),
                                                     SXML_BYTE_VIEW_FROM_LITERAL("contains"));
    if (lookup.atom_count != 2 || !reads(lookup.atoms[0], map_slot) || !reads(lookup.atoms[1], key)) {
        return false;
    }
    plan->keeps_present = true;
    reader tail = row;
    sxml_ir_slot negation;
    const sxml_ir_atom_view negate = call_arguments(row.unit, take_let(&tail, &negation),
                                                     SXML_BYTE_VIEW_FROM_LITERAL("not"));
    if (negate.atom_count == 1 && reads(negate.atoms[0], condition)) {
        row = tail;
        condition = negation;
        plan->keeps_present = false;
    }
    const sxml_ir_expression *choose = current(row);
    if (choose->expression_kind != SXML_IR_EXPRESSION_KIND_CONDITIONAL ||
        choose->deferred_input.value != 0 || !reads(choose->conditional.condition, condition)) {
        return false;
    }
    const sxml_ir_expression *keep = sxml_ir_unit_get_expression(row.unit, choose->conditional.then_branch);
    if (keep->expression_kind != SXML_IR_EXPRESSION_KIND_ATOM || !reads(keep->atom, focus) ||
        !is_empty_expression(sxml_ir_unit_get_expression(row.unit, choose->conditional.else_branch))) {
        return false;
    }
    const sxml_ir_atom source = coerce->coercion.value;
    if (reads(source, members) || reads(source, witness)) {
        return false;
    }
    plan->membership_map = source;
    return true;
}

static bool compile_distinct_members(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *map_binding = current(row);
    sxml_ir_slot mapped;
    const sxml_ir_expression *map = take_let(&row, &mapped);
    if (map == NULL || map->expression_kind != SXML_IR_EXPRESSION_KIND_MAP || map->item_demand != 0 ||
        map->map.flags != 0 || map->map.focus.context_position.value != 0 ||
        map->map.focus.context_size.value != 0) {
        return false;
    }
    const sxml_ir_expression *coerce_binding = current(row);
    sxml_ir_slot values;
    if (!take_coerce(&row, (expected_coercion){.input = mapped,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &values)) {
        return false;
    }
    const sxml_ir_expression *consumer = tail_value(row);
    if (consumer->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
        if (!map_binding->let.has_single_reader || !coerce_binding->let.has_single_reader) {
            return false;
        }
        consumer = take_let(&row, &plan->result_slot);
        plan->continuation = row.expression;
    }
    const sxml_ir_atom_view args = call_arguments(row.unit, consumer,
                                                   SXML_BYTE_VIEW_FROM_LITERAL("distinct-values"));
    if (args.atom_count != 1 || !reads(args.atoms[0], values) || !codepoint_default(row.unit)) {
        return false;
    }

    row.expression = map->map.body;
    sxml_ir_slot selected;
    const sxml_ir_expression *lookup = take_let(&row, &selected);
    if (lookup == NULL || lookup->expression_kind != SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL ||
        lookup->item_demand != 0 || lookup->dynamic_call.arguments.atom_count != 1) {
        return false;
    }
    const sxml_ir_atom_view indexes = sxml_ir_unit_get_atoms(row.unit, lookup->dynamic_call.arguments);
    if (indexes.atom_count != 1 || !reads(indexes.atoms[0], map->map.focus.context_value)) {
        return false;
    }
    if (reads(lookup->dynamic_call.function_item, map->map.focus.context_value)) {
        return false;
    }
    if (!is_wildcard_lookup(tail_value(row), selected)) {
        sxml_ir_slot members;
        if (!is_wildcard_lookup(take_let(&row, &members), selected) ||
            !describe_membership(row, members, plan) ||
            reads(plan->membership_map, selected) ||
            reads(plan->membership_map, map->map.focus.context_value)) {
            return false;
        }
    }
    plan->reduction = SXML_REGISTER_DISTINCT;
    plan->input_rows = map->map.input;
    plan->indexed_array = lookup->dynamic_call.function_item;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_OPEN_DISTINCT});
    const uint8_t next_index = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT_INDEX});
    const uint8_t next_member = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_NEXT_MEMBER, .target = next_index});
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_ADD_DISTINCT, .target = next_member});
    plan->instructions[next_index].target = plan->instruction_count;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_FINISH_DISTINCT});
    return true;
}

static const sxml_ir_map *describe_entry_projection(reader *row, sxml_ir_slot *true_value) {
    const sxml_ir_expression *body = current(*row);
    if (body->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
        sxml_ir_slot witness;
        const sxml_ir_expression *some = take_let(row, &witness);
        const sxml_ir_expression *if_nonempty = take_let(row, true_value);
        if (some == NULL || some->expression_kind != SXML_IR_EXPRESSION_KIND_QUANTIFIED ||
            some->quantified.quantifier != SXML_IR_QUANTIFIER_SOME ||
            !is_true_literal((reader){row->unit, some->quantified.condition}) ||
            if_nonempty == NULL || if_nonempty->expression_kind != SXML_IR_EXPRESSION_KIND_CONDITIONAL ||
            !reads(if_nonempty->conditional.condition, witness) ||
            !is_empty_expression(sxml_ir_unit_get_expression(row->unit, if_nonempty->conditional.else_branch))) {
            return NULL;
        }
        const sxml_ir_expression *value =
            sxml_ir_unit_get_expression(row->unit, if_nonempty->conditional.then_branch);
        if (!is_builtin_call(value, SXML_BYTE_VIEW_FROM_LITERAL("true")) ||
            value->static_call.arguments.atom_count != 0) {
            return NULL;
        }
        body = current(*row);
        if (body->expression_kind != SXML_IR_EXPRESSION_KIND_MAP ||
            body->map.input.atom_kind != SXML_IR_ATOM_KIND_SLOT ||
            !reads(some->quantified.input, body->map.input.slot)) {
            return NULL;
        }
    }
    if (body->expression_kind != SXML_IR_EXPRESSION_KIND_MAP || body->deferred_input.value != 0 ||
        body->item_demand != 0 || body->map.flags != 0 ||
        body->map.focus.context_position.value != 0 || body->map.focus.context_size.value != 0) {
        return NULL;
    }
    row->expression = body->map.body;
    return &body->map;
}

static bool compile_map_append(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *entries_binding = current(row);
    sxml_ir_slot entries_slot, maps_slot, converted;
    const sxml_ir_expression *entries = take_let(&row, &entries_slot);
    const sxml_ir_expression *maps_binding = current(row);
    const sxml_ir_expression *maps = take_let(&row, &maps_slot);
    if (entries == NULL || entries->item_demand != 0 || maps == NULL ||
        maps->expression_kind != SXML_IR_EXPRESSION_KIND_SEQUENCE || maps->item_demand != 0) {
        return false;
    }
    const sxml_ir_atom_view parts = sxml_ir_unit_get_atoms(row.unit, maps->sequence);
    if (parts.atom_count != 2 || reads(parts.atoms[0], entries_slot) ||
        !reads(parts.atoms[1], entries_slot)) {
        return false;
    }
    const sxml_ir_expression *coerce_binding = current(row);
    if (!take_coerce(&row, (expected_coercion){.input = maps_slot,
             .type = SXML_TYPE_MAP, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}, &converted)) {
        return false;
    }
    const sxml_ir_expression *consumer = tail_value(row);
    if (consumer->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
        if (!entries_binding->let.has_single_reader || !maps_binding->let.has_single_reader ||
            !coerce_binding->let.has_single_reader) {
            return false;
        }
        consumer = take_let(&row, &plan->result_slot);
        plan->continuation = row.expression;
    }
    const sxml_ir_atom_view args = call_arguments(row.unit, consumer, SXML_BYTE_VIEW_FROM_LITERAL("merge"));
    if (args.atom_count != 1 || !reads(args.atoms[0], converted)) {
        return false;
    }

    row.expression = entries_binding->let.bound_expression;
    sxml_ir_slot implicit_true = {0};
    const sxml_ir_map *projection = describe_entry_projection(&row, &implicit_true);
    sxml_ir_slot key;
    if (projection == NULL ||
        !take_coerce(&row, (expected_coercion){.input = projection->focus.context_value,
             .type = SXML_TYPE_XS_ANY_ATOMIC_TYPE, .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}, &key)) {
        return false;
    }
    const sxml_ir_atom_view arguments =
        call_arguments(row.unit, tail_value(row), SXML_BYTE_VIEW_FROM_LITERAL("entry"));
    if (arguments.atom_count != 2 || !reads(arguments.atoms[0], key) ||
        reads(arguments.atoms[1], projection->focus.context_value) || reads(arguments.atoms[1], key) ||
        (implicit_true.value != 0 && !reads(arguments.atoms[1], implicit_true))) {
        return false;
    }
    plan->reduction = SXML_REGISTER_APPEND_MAP;
    plan->input_rows = projection->input;
    plan->base_map = parts.atoms[0];
    if (implicit_true.value == 0) {
        plan->entry_value = arguments.atoms[1];
    }
    plan->may_consume_base = plan->base_map.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
        !reads(plan->entry_value, plan->base_map.slot) &&
        sxml_ir_tail_does_not_read_slot(row.unit, plan->continuation, plan->base_map.slot);
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_APPEND_MAP_KEYS});
    return true;
}

static bool describe_collection_projection(const sxml_ir_unit *unit, const sxml_ir_expression *producer,
                                            sxml_register_plan *plan) {
    if (producer->expression_kind == SXML_IR_EXPRESSION_KIND_LOOKUP &&
        producer->lookup.key.atom_kind == SXML_IR_ATOM_KIND_NONE && producer->item_demand == 0 &&
        producer->deferred_input.value == 0) {
        plan->cardinality_source = SXML_REGISTER_CARDINALITY_LOOKUP_ITEMS;
        plan->input_rows = producer->lookup.value;
        return true;
    }
    if (producer->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
        producer->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
        return false;
    }
    const sxml_native_function *target = producer->static_call.target.native_function;
    const sxml_byte_view name = target->local_name;
    if (target->function_namespace == SXML_NAMESPACE_MAP_FUNCTIONS) {
        if (sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("keys")) ||
            sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("entries"))) {
            plan->cardinality_source = SXML_REGISTER_CARDINALITY_MAP_ENTRIES;
        } else if (sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("items"))) {
            plan->cardinality_source = SXML_REGISTER_CARDINALITY_MAP_ITEMS;
        } else {
            return false;
        }
    } else if (target->function_namespace == SXML_NAMESPACE_ARRAY_FUNCTIONS &&
               sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("items"))) {
        plan->cardinality_source = SXML_REGISTER_CARDINALITY_ARRAY_ITEMS;
    } else {
        return false;
    }
    const sxml_ir_atom_view args = call_arguments(unit, producer, name);
    if (args.atom_count != 1) {
        return false;
    }
    plan->input_rows = args.atoms[0];
    return true;
}

static bool compile_collection_cardinality(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *binding = current(row);
    sxml_ir_slot projected;
    const sxml_ir_expression *producer = take_let(&row, &projected);
    if (producer == NULL || !describe_collection_projection(row.unit, producer, plan)) {
        return false;
    }
    const sxml_ir_expression *consumer = tail_value(row);
    if (consumer->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
        if (!binding->let.has_single_reader) {
            return false;
        }
        consumer = take_let(&row, &plan->result_slot);
        plan->continuation = row.expression;
    }
    if (!reduction_call(row.unit, (reduction_candidate){.call = consumer, .input = projected},
                        &plan->reduction)) {
        return false;
    }
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_COUNT_COLLECTION});
    return true;
}

static bool compile_text_consumer(reader row, sxml_register_plan *plan) {
    const sxml_ir_expression *binding = current(row);
    if (binding->deferred_input.value != 0) {
        return false;
    }
    sxml_ir_slot argument, string, atomic;
    const sxml_ir_expression *input = take_let(&row, &argument);
    if (input == NULL || input->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE ||
        input->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
        input->coercion.sequence_type.item_type.index != SXML_TYPE_ITEM ||
        input->coercion.sequence_type.occurrence != SXML_OCCURRENCE_ZERO_OR_ONE) {
        return false;
    }
    const sxml_ir_atom_view conversion = call_arguments(
        row.unit, take_let(&row, &string), SXML_BYTE_VIEW_FROM_LITERAL("string"));
    if (conversion.atom_count != 1 || !reads(conversion.atoms[0], argument)) {
        return false;
    }
    const sxml_ir_expression *coerce = take_let(&row, &atomic);
    if (coerce == NULL || coerce->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE ||
        coerce->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
        coerce->coercion.sequence_type.occurrence != SXML_OCCURRENCE_ZERO_OR_ONE ||
        !reads(coerce->coercion.value, string)) {
        return false;
    }
    plan->input_rows = input->coercion.value;
    const sxml_ir_expression *consumer = tail_value(row);
    if (coerce->coercion.sequence_type.item_type.index == SXML_TYPE_XS_ANY_ATOMIC_TYPE) {
        const sxml_ir_atom_view length = call_arguments(
            row.unit, consumer, SXML_BYTE_VIEW_FROM_LITERAL("string-length"));
        if (length.atom_count != 1 || !reads(length.atoms[0], atomic)) {
            return false;
        }
        plan->reduction = SXML_REGISTER_STRING_LENGTH;
        emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_READ_STRING_LENGTH});
        return true;
    }
    if (coerce->coercion.sequence_type.item_type.index != SXML_TYPE_XS_STRING) {
        return false;
    }
    const sxml_ir_atom_view test = call_arguments(
        row.unit, consumer, SXML_BYTE_VIEW_FROM_LITERAL("contains"));
    if (test.atom_count != 2 || !reads(test.atoms[0], atomic) ||
        test.atoms[1].atom_kind != SXML_IR_ATOM_KIND_CONSTANT || !codepoint_default(row.unit)) {
        return false;
    }
    const sxml_sequence needle = sxml_ir_unit_get_constant(row.unit, test.atoms[1].constant);
    sxml_atomic_datum datum;
    if (sxml_item_get_type_annotation(needle.content).index != SXML_TYPE_XS_STRING ||
        sxml_atomic_item_get_datum(needle.content, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_STRING) {
        return false;
    }
    plan->indexed_value = datum.datum_details.string.utf8;
    plan->reduction = SXML_REGISTER_STRING_CONTAINS;
    emit(plan, (sxml_register_instruction){.opcode = SXML_REGISTER_TEST_STRING_CONTAINS});
    return true;
}

static sxml_status store_plan(sxml_ir_unit *unit, sxml_register_plan *plan) {
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(unit->allocator,
        (sxml_allocation_request){.byte_count = sizeof(*plan), .alignment = alignof(sxml_register_plan)},
        &memory);
    if (status == SXML_STATUS_OK) {
        plan->next = unit->register_plan;
        unit->register_plan = memory;
        *unit->register_plan = *plan;
        unit->expressions[plan->entry.value].register_plan = memory;
    }
    return status;
}

static sxml_status compile_region(sxml_ir_unit *unit, sxml_ir_expression_index index) {
    bool (*const compilers[])(reader, sxml_register_plan *) = {
        compile_reduction, compile_nested_reduction, compile_attribute_reduction, compile_report, compile_group, compile_join, compile_child_count_report,
        compile_path_integer_sum, compile_integer_sum, compile_distinct_members, compile_map_append,
    };
    for (size_t compiler = 0; compiler < sizeof(compilers) / sizeof(*compilers); ++compiler) {
        sxml_register_plan plan = {.entry = index};
        if (!compilers[compiler]((reader){unit, index}, &plan) || !sxml_register_plan_verify(&plan)) {
            continue;
        }
        return store_plan(unit, &plan);
    }
    return SXML_STATUS_OK;
}

typedef struct {
    sxml_ir_expression_index *work;
    uint8_t *seen;
    size_t pending;
    uint32_t count;
} region_walk;

static void visit(region_walk *walk, sxml_ir_expression_index index) {
    if (index.value != 0 && index.value < walk->count && !walk->seen[index.value]) {
        walk->seen[index.value] = 1;
        walk->work[walk->pending++] = index;
    }
}

static bool has_register_consumer(const sxml_ir_unit *unit) {
    bool has_string = false;
    bool has_text_consumer = false;
    for (uint32_t expression_index = 1; expression_index < unit->expression_count; ++expression_index) {
        const sxml_ir_expression *expr = &unit->expressions[expression_index];
        if (expr->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
            expr->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
            continue;
        }
        const sxml_byte_view name = expr->static_call.target.native_function->local_name;
        has_string |= sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("string"));
        has_text_consumer |= sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("string-length")) ||
                             sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("contains"));
        if (sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("string-join")) ||
            sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("count")) ||
            sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("exists")) ||
            sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("empty")) ||
            sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("sum")) ||
            sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("distinct-values")) ||
            sxml_byte_view_equals(name, SXML_BYTE_VIEW_FROM_LITERAL("merge"))) {
            return true;
        }
    }
    return has_string && has_text_consumer;
}

sxml_status sxml_ir_compile_register_plan(sxml_ir_unit *unit) {
    sxml_status status = sxml_compile_scalar_functions(unit);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!has_register_consumer(unit)) {
        return sxml_ir_unit_compile_bytecode(unit);
    }
    /* Walk supported value regions of all functions. Keep updating and
       stream regions in the semantic evaluator. */
    void *work = NULL;
    void *seen = NULL;
    const uint32_t count = unit->expression_count;
    status = sxml_allocator_allocate_array(unit->allocator,
        (sxml_array_allocation_request){.element_count = count, .element_size = sizeof(sxml_ir_expression_index),
            .element_alignment = alignof(sxml_ir_expression_index)}, &work);
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(unit->allocator,
            (sxml_allocation_request){.byte_count = count, .alignment = 1}, &seen);
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(unit->allocator, work);
        return status;
    }
    memset(seen, 0, count);
    region_walk walk = {.work = work, .seen = seen, .count = count};
    for (uint32_t function = 1; function < unit->function_count; ++function) {
        visit(&walk, unit->functions[function].body);
    }
    while (status == SXML_STATUS_OK && walk.pending != 0) {
        const sxml_ir_expression_index index = walk.work[--walk.pending];
        const sxml_ir_expression *expression = sxml_ir_unit_get_expression(unit, index);
        if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
            const sxml_ir_expression *bound =
                sxml_ir_unit_get_expression(unit, expression->let.bound_expression);
            if (bound->expression_kind == SXML_IR_EXPRESSION_KIND_STEP &&
                bound->step.axis == SXML_AXIS_CHILD &&
                sxml_ir_unit_get_expression(unit, expression->let.body)->expression_kind ==
                    SXML_IR_EXPRESSION_KIND_LET) {
                sxml_register_plan plan = {.entry = index};
                if (compile_child_witness_prefix((reader){unit, index}, &plan) &&
                    sxml_register_plan_verify(&plan)) {
                    status = store_plan(unit, &plan);
                }
            } else if (bound->expression_kind == SXML_IR_EXPRESSION_KIND_MAP ||
                bound->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
                status = compile_region(unit, index);
            } else if (bound->expression_kind == SXML_IR_EXPRESSION_KIND_COERCE &&
                       bound->coercion.sequence_type.item_type.index == SXML_TYPE_ITEM &&
                       bound->coercion.sequence_type.occurrence == SXML_OCCURRENCE_ZERO_OR_ONE) {
                sxml_register_plan plan = {.entry = index};
                if (compile_text_consumer((reader){unit, index}, &plan) && sxml_register_plan_verify(&plan)) {
                    status = store_plan(unit, &plan);
                }
            } else if (bound->expression_kind == SXML_IR_EXPRESSION_KIND_LOOKUP &&
                       bound->lookup.key.atom_kind == SXML_IR_ATOM_KIND_NONE) {
                sxml_register_plan plan = {.entry = index};
                if (compile_collection_cardinality((reader){unit, index}, &plan) && sxml_register_plan_verify(&plan)) {
                    status = store_plan(unit, &plan);
                }
            } else if (bound->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL &&
                       bound->static_call.target.target_kind == SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
                const sxml_native_function *target = bound->static_call.target.native_function;
                if (target->function_namespace == SXML_NAMESPACE_MAP_FUNCTIONS ||
                    target->function_namespace == SXML_NAMESPACE_ARRAY_FUNCTIONS) {
                    sxml_register_plan plan = {.entry = index};
                    if (compile_collection_cardinality((reader){unit, index}, &plan) &&
                        sxml_register_plan_verify(&plan)) {
                        status = store_plan(unit, &plan);
                    }
                }
            }
            visit(&walk, expression->let.body);
            visit(&walk, expression->let.bound_expression);
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_CONDITIONAL) {
            visit(&walk, expression->conditional.then_branch);
            visit(&walk, expression->conditional.else_branch);
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_MAP) {
            visit(&walk, expression->map.body);
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_FILTER) {
            visit(&walk, expression->filter.predicate);
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_GLOBAL_READ) {
            visit(&walk, expression->global_read.body);
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR ||
                   expression->expression_kind == SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR ||
                   expression->expression_kind == SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR) {
            visit(&walk, expression->node_construction.content);
        }
    }
    sxml_allocator_release(unit->allocator, seen);
    sxml_allocator_release(unit->allocator, work);
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_compile_bytecode(unit);
    }
    return status;
}

static void write_name(sxml_text_form_writer *out, sxml_name_pool *pool, sxml_name_identifier name) {
    sxml_name_parts parts;
    if (sxml_name_pool_get_name_parts(pool, name, &parts) == SXML_STATUS_OK) {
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

static void write_literal(sxml_text_form_writer *out, sxml_byte_view literal) {
    sxml_text_form_write_text(out, "'");
    for (size_t offset = 0; offset < literal.byte_count; ++offset) {
        const uint8_t byte = literal.bytes[offset];
        if (byte == '\n') {
            sxml_text_form_write_text(out, "\\n");
        } else if (byte == '\r') {
            sxml_text_form_write_text(out, "\\r");
        } else if (byte == '\t') {
            sxml_text_form_write_text(out, "\\t");
        } else {
            if (byte == '\'' || byte == '\\') {
                sxml_text_form_write_text(out, "\\");
            }
            sxml_text_form_write_bytes(out, (sxml_byte_view){.bytes = literal.bytes + offset, .byte_count = 1});
        }
    }
    sxml_text_form_write_text(out, "'");
}

sxml_status sxml_register_plan_write(const sxml_ir_unit *unit, sxml_memory_view output,
                                     size_t *byte_count) {
    if (byte_count == NULL || (output.bytes == NULL && output.byte_count != 0)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_text_form_writer out = {.output = output};
    const sxml_register_plan *plan = unit->register_plan;
    for (; plan != NULL; plan = plan->next) {
        static const char *names[] = {"OpenPath", "OpenText", "Next", "ReadField", "DecimalGE",
            "JumpFalse", "AppendRow", "Jump", "FinishText", "BuildJoinCounts", "OpenHash",
            "HashCount", "SortKeys", "NextKey", "LookupCount", "OpenReduction", "Tally",
            "FinishReduction", "AttributeTally", "OpenValues", "NextValue", "CastInteger",
            "IntegerBinary", "AddInteger", "AffineSum", "OpenDistinct", "NextIndex",
            "NextMember", "AddDistinct", "FinishDistinct", "AppendMapKeys", "CountCollection",
            "ReadStringLength", "TestStringContains", "SumPolynomial", "TallyJoin", "TextEquals", "ReportChildCounts", "ChildWitnessPrefix"};
        sxml_name_pool *pool = sxml_item_heap_get_name_pool(unit->item_heap);
        const bool kernel = plan->instruction_count == 1;
        sxml_text_form_write_text(&out, kernel ? "Register kernel (ordinary IR fallback)\n"
                                              : "Register plan (ordinary IR fallback)\n");
        for (size_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
            const sxml_register_instruction instruction = plan->instructions[instruction_index];
            if (!kernel) {
                sxml_text_form_write_unsigned(&out, instruction_index);
                sxml_text_form_write_text(&out, " ");
            }
            sxml_text_form_write_text(&out, names[instruction.opcode]);
            switch (instruction.opcode) {
            case SXML_REGISTER_BUILD_JOIN_COUNTS:
            case SXML_REGISTER_OPEN_PATH: {
                const bool join = instruction.opcode == SXML_REGISTER_BUILD_JOIN_COUNTS;
                const uint8_t cursor = join ? 0 : instruction.operand;
                const sxml_forward_path *path = cursor == 0 ? &plan->path : &plan->inner_path;
                if (join) {
                    sxml_text_form_write_text(&out, " $");
                    sxml_text_form_write_unsigned(&out, plan->input_rows.slot.value);
                    sxml_text_form_write_text(&out, " using probe keys or a full query-time index;");
                }
                sxml_text_form_write_text(&out, " c");
                sxml_text_form_write_unsigned(&out, cursor);
                sxml_text_form_write_text(&out, " <- ");
                if (cursor != 0) {
                    sxml_text_form_write_text(&out, "r");
                    sxml_text_form_write_unsigned(&out, instruction.row);
                }
                for (size_t step_index = 0; step_index < path->count; ++step_index) {
                    sxml_text_form_write_text(&out, "/");
                    if (path->steps[step_index].name.index == 0) {
                        sxml_text_form_write_text(&out, "*");
                    } else {
                        write_name(&out, pool, path->steps[step_index].name);
                    }
                }
                break;
            }
            case SXML_REGISTER_READ_FIELD: {
                const sxml_register_field field = plan->fields[instruction.operand];
                sxml_text_form_write_text(&out, " r");
                sxml_text_form_write_unsigned(&out, instruction.row);
                if (field.child.index != 0) {
                    sxml_text_form_write_text(&out, "/");
                    write_name(&out, pool, field.child);
                }
                if (field.attribute.index != 0) {
                    sxml_text_form_write_text(&out, "/@");
                    write_name(&out, pool, field.attribute);
                }
                sxml_text_form_write_text(&out, " -> t");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            }
            case SXML_REGISTER_DECIMAL_GE:
                sxml_text_form_write_text(&out, " t");
                sxml_text_form_write_unsigned(&out, instruction.operand);
                sxml_text_form_write_text(&out, " >= ");
                sxml_text_form_write_unsigned(&out, plan->minimum);
                sxml_text_form_write_text(&out, " -> p0");
                break;
            case SXML_REGISTER_NEXT:
                sxml_text_form_write_text(&out, " c");
                sxml_text_form_write_unsigned(&out, instruction.operand);
                sxml_text_form_write_text(&out, " -> r");
                sxml_text_form_write_unsigned(&out, instruction.row);
                sxml_text_form_write_text(&out, "; end ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_JUMP_FALSE:
                sxml_text_form_write_text(&out, " p0 -> ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_JUMP:
                sxml_text_form_write_text(&out, " ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_OPEN_TEXT:
                if (sxml_byte_view_equals(plan->separator, SXML_BYTE_VIEW_FROM_LITERAL("\n"))) {
                    sxml_text_form_write_text(&out, " separator LF");
                } else {
                    sxml_text_form_write_text(&out, " separator ");
                    write_literal(&out, plan->separator);
                }
                break;
            case SXML_REGISTER_APPEND_ROW:
                for (uint8_t part_index = 0; part_index < plan->part_count; ++part_index) {
                    const sxml_register_part value = plan->parts[part_index];
                    sxml_text_form_write_text(&out, " ");
                    if (value.reads_register) {
                        sxml_text_form_write_text(&out, "t");
                        sxml_text_form_write_unsigned(&out, value.text_register);
                    } else {
                        write_literal(&out, value.literal);
                    }
                }
                break;
            case SXML_REGISTER_HASH_COUNT:
                sxml_text_form_write_text(&out, " r0");
                if (plan->group_key.child.index != 0) {
                    sxml_text_form_write_text(&out, "/");
                    write_name(&out, pool, plan->group_key.child);
                }
                if (plan->group_key.attribute.index != 0) {
                    sxml_text_form_write_text(&out, "/@");
                    write_name(&out, pool, plan->group_key.attribute);
                }
                break;
            case SXML_REGISTER_NEXT_KEY:
                sxml_text_form_write_text(&out, " -> t0, t1; end ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_LOOKUP_COUNT:
                sxml_text_form_write_text(&out, " t");
                sxml_text_form_write_unsigned(&out, instruction.operand);
                sxml_text_form_write_text(&out, " -> t");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_CHILD_WITNESS_PREFIX:
                sxml_text_form_write_text(&out, " ");
                write_name(&out, pool, plan->path.steps[0].name);
                sxml_text_form_write_text(&out, " with child ");
                write_name(&out, pool, plan->indexed_element);
                sxml_text_form_write_text(&out, " limit ");
                sxml_text_form_write_unsigned(&out, plan->minimum);
                break;
            case SXML_REGISTER_REPORT_CHILD_COUNTS:
                for (uint8_t field = 0; field < plan->field_count; ++field) {
                    sxml_text_form_write_text(&out, " ");
                    write_name(&out, pool, plan->fields[field].child);
                }
                break;
            case SXML_REGISTER_TEXT_EQUALS:
                sxml_text_form_write_text(&out, " t");
                sxml_text_form_write_unsigned(&out, instruction.operand);
                sxml_text_form_write_text(&out, " = ");
                write_literal(&out, plan->indexed_value);
                break;
            case SXML_REGISTER_TALLY_JOIN:
                sxml_text_form_write_text(&out, " t");
                sxml_text_form_write_unsigned(&out, instruction.operand);
                sxml_text_form_write_text(&out, " -> tally; then ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_ATTRIBUTE_TALLY:
                sxml_text_form_write_text(&out, " r0/");
                write_name(&out, pool, plan->indexed_element);
                sxml_text_form_write_text(&out, "[@");
                write_name(&out, pool, plan->indexed_attribute);
                sxml_text_form_write_text(&out, "=");
                write_literal(&out, plan->indexed_value);
                sxml_text_form_write_text(&out, "] using document index or named scan");
                break;
            case SXML_REGISTER_OPEN_REDUCTION:
                sxml_text_form_write_text(&out, plan->reduction == SXML_REGISTER_COUNT ? " count" :
                    plan->reduction == SXML_REGISTER_EXISTS ? " exists" :
                    plan->reduction == SXML_REGISTER_SUM ? " sum" : " empty");
                break;
            case SXML_REGISTER_OPEN_VALUES:
                if (plan->path.count == 0) {
                    sxml_text_form_write_text(&out, " c0 <- value sequence");
                    break;
                }
                sxml_text_form_write_text(&out, " c0 <- ");
                for (size_t step_index = 0; step_index < plan->path.count; ++step_index) {
                    sxml_text_form_write_text(&out, plan->path.steps[step_index].axis == SXML_AXIS_ATTRIBUTE
                                                    ? "/@" : "/");
                    if (plan->path.steps[step_index].name.index == 0) {
                        sxml_text_form_write_text(&out, "*");
                    } else {
                        write_name(&out, pool, plan->path.steps[step_index].name);
                    }
                }
                break;
            case SXML_REGISTER_NEXT_VALUE:
                sxml_text_form_write_text(&out, " c0 -> v0; end ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_CAST_INTEGER:
                sxml_text_form_write_text(&out, " v0 -> i0");
                break;
            case SXML_REGISTER_INTEGER_BINARY: {
                static const char *operators[] = {"+", "-", "*", "", "idiv", "mod"};
                sxml_text_form_write_text(&out, " ");
                sxml_text_form_write_text(&out, operators[instruction.operand]);
                sxml_text_form_write_text(&out, " -> i0");
                break;
            }
            case SXML_REGISTER_ADD_INTEGER:
                sxml_text_form_write_text(&out, " sum <- sum + i0; jump ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_AFFINE_SUM:
                sxml_text_form_write_text(&out, " try summing a range by its endpoints; jump ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_TALLY:
                sxml_text_form_write_text(&out, " r");
                sxml_text_form_write_unsigned(&out, instruction.row);
                sxml_text_form_write_text(&out, " -> ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            case SXML_REGISTER_FINISH_REDUCTION:
            case SXML_REGISTER_FINISH_DISTINCT:
            case SXML_REGISTER_APPEND_MAP_KEYS:
            case SXML_REGISTER_COUNT_COLLECTION:
            case SXML_REGISTER_READ_STRING_LENGTH:
            case SXML_REGISTER_SUM_POLYNOMIAL:
                if (instruction.opcode == SXML_REGISTER_APPEND_MAP_KEYS && plan->may_consume_base) {
                    sxml_text_form_write_text(&out, " may reuse private base");
                }
                if (plan->result_slot.value != 0) {
                    sxml_text_form_write_text(&out, " -> $");
                    sxml_text_form_write_unsigned(&out, plan->result_slot.value);
                    sxml_text_form_write_text(&out, "; resume IR");
                }
                break;
            case SXML_REGISTER_TEST_STRING_CONTAINS:
                sxml_text_form_write_text(&out, " ");
                write_literal(&out, plan->indexed_value);
                break;
            case SXML_REGISTER_OPEN_HASH:
                sxml_text_form_write_text(&out, " inline keys, promote to hash");
                break;
            case SXML_REGISTER_SORT_KEYS:
            case SXML_REGISTER_FINISH_TEXT:
            case SXML_REGISTER_OPEN_DISTINCT:
                break;
            case SXML_REGISTER_NEXT_INDEX:
            case SXML_REGISTER_NEXT_MEMBER:
            case SXML_REGISTER_ADD_DISTINCT:
                if (instruction.opcode == SXML_REGISTER_ADD_DISTINCT &&
                    plan->membership_map.atom_kind != SXML_IR_ATOM_KIND_NONE) {
                    sxml_text_form_write_text(&out, plan->keeps_present
                        ? " with map membership" : " without map membership");
                }
                sxml_text_form_write_text(&out, " -> ");
                sxml_text_form_write_unsigned(&out, instruction.target);
                break;
            }
            sxml_text_form_write_text(&out, "\n");
        }
        if (plan->scalar_body.value != 0) {
            sxml_text_form_write_text(&out, "Eligibility: bounded integer polynomial on a stored progression\n");
        } else if (plan->reduction == SXML_REGISTER_SUM) {
            sxml_text_form_write_text(&out, plan->path.count == 0
                ? "Eligibility: stored value sequence"
                : "Eligibility: completed arena with flat untyped values");
            sxml_text_form_write_text(&out, ", inline integer arithmetic, default depth and step budgets\n");
        } else if (plan->reduction == SXML_REGISTER_DISTINCT) {
            sxml_text_form_write_text(&out,
                "Eligibility: stored arrays and integer values within the indexed array's bounds\n");
        } else if (plan->reduction == SXML_REGISTER_APPEND_MAP) {
            sxml_text_form_write_text(&out, "Eligibility: a base map and stored atomic key values\n");
        } else if (plan->cardinality_source != SXML_REGISTER_CARDINALITY_NONE) {
            sxml_text_form_write_text(&out, "Eligibility: a stored map or array projection\n");
        } else if (plan->reduction == SXML_REGISTER_STRING_LENGTH ||
                   plan->reduction == SXML_REGISTER_STRING_CONTAINS) {
            sxml_text_form_write_text(&out, "Eligibility: one XML node with readable arena text\n");
        } else {
            sxml_text_form_write_text(&out,
                "Eligibility: completed arena, compatible field types and cardinalities, default step budget\n");
        }
    }
    const bool has_scalar_functions = sxml_write_scalar_functions(unit, &out);
    for (const sxml_ir_named_dispatch *dispatch = unit->named_dispatches;
         dispatch != NULL; dispatch = dispatch->next) {
        sxml_text_form_write_text(&out, "Named element dispatch: ");
        sxml_text_form_write_unsigned(&out, dispatch->case_count);
        sxml_text_form_write_text(&out, " names, with ordinary IR fallback\n");
    }
    if (!has_scalar_functions && unit->register_plan == NULL && unit->named_dispatches == NULL) {
        sxml_text_form_write_text(&out, "Ordinary IR\n");
    }
    *byte_count = out.byte_count;
    return out.byte_count > output.byte_count ? SXML_STATUS_CAPACITY_EXCEEDED : SXML_STATUS_OK;
}
