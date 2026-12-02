#include "scalar_plan_internal.h"

#include "function_library_internal.h"
#include "operator_internal.h"
#include "register_plan_internal.h"
#include "xdm_internal.h"

#include <stdalign.h>
#include <string.h>

enum { SXML_SCALAR_MAX_INLINE_DEPTH = 3 };

typedef struct scalar_compiler {
    const sxml_ir_function *function;
    sxml_ir_function_index index;
    uint8_t instruction_count;
    uint16_t helper_cost;
    uint8_t first_constant;
    uint8_t next_local;
    uint8_t temporary_end;
    uint8_t inline_depth;
    uint8_t maximum_inline_depth;
    sxml_ir_function_index inlined[SXML_SCALAR_MAX_INLINE_DEPTH];
    bool folds_children;
    bool uses_node;
    bool reads_first_parameter;
    bool restarts;
    bool maps_region;
    bool maps_elements;
    bool maps_doubles;
    bool has_branches;
    uint32_t constant_booleans;
    uint32_t promoted_constants;
    uint32_t captured_registers;
    sxml_scalar_loop_captures *loop_captures;
    sxml_ir_slot region_slots[SXML_SCALAR_MAX_SLOTS];
    int64_t constants[SXML_SCALAR_MAX_SLOTS];
    sxml_scalar_instruction instructions[SXML_SCALAR_MAX_INSTRUCTIONS];
} scalar_compiler;

typedef struct scalar_reader {
    uint32_t values;
    sxml_ir_expression_index index;
    sxml_ir_slot row; /* The current XML row, which has no scalar register. */
    uint8_t inline_local;
    uint8_t parameter_count;
    uint8_t parameters[SXML_SCALAR_MAX_PARAMETERS];
    bool in_tail_position;
} scalar_reader;

static bool reads(sxml_ir_atom atom, sxml_ir_slot slot) {
    return atom.atom_kind == SXML_IR_ATOM_KIND_SLOT && atom.slot.value == slot.value;
}

static sxml_scalar_instruction *emit(scalar_compiler *compiler, sxml_scalar_opcode opcode,
                                      uint8_t output) {
    if (compiler->instruction_count == SXML_SCALAR_MAX_INSTRUCTIONS) {
        return NULL;
    }
    sxml_scalar_instruction *instruction = &compiler->instructions[compiler->instruction_count++];
    *instruction = (sxml_scalar_instruction){.opcode = opcode, .output = output};
    compiler->has_branches |= opcode == SXML_SCALAR_BRANCH_FALSE;
    return instruction;
}

static uint8_t register_of(scalar_reader reader, uint8_t slot) {
    if (reader.inline_local == 0) {
        return slot;
    }
    if (slot <= reader.parameter_count) {
        return reader.parameters[slot - 1];
    }
    return (uint8_t)(reader.inline_local + slot - reader.parameter_count - 1);
}

static uint8_t region_register(const scalar_compiler *compiler, sxml_ir_slot slot) {
    for (uint8_t index = 1; index < compiler->next_local; ++index) {
        if (compiler->region_slots[index].value == slot.value) {
            return index;
        }
    }
    return 0;
}

static uint8_t bind_region_register(scalar_compiler *compiler, sxml_ir_slot slot) {
    if (compiler->next_local == compiler->first_constant ||
        (compiler->captured_registers != 0 &&
         (compiler->captured_registers & (UINT32_C(1) << region_register(compiler, slot))) != 0)) {
        return 0;
    }
    const uint8_t binding = compiler->next_local++;
    compiler->region_slots[binding] = slot;
    return binding;
}

static bool same_capture_source(sxml_ir_atom first, sxml_ir_atom second) {
    return first.atom_kind == second.atom_kind &&
           (first.atom_kind == SXML_IR_ATOM_KIND_SLOT ? first.slot.value == second.slot.value
               : first.global_variable.value == second.global_variable.value);
}

static bool load_loop_capture(scalar_compiler *compiler, sxml_ir_atom atom, uint8_t *slot) {
    sxml_scalar_loop_captures *captures = compiler->loop_captures;
    for (uint8_t i = 0; i < captures->count; ++i) {
        if (same_capture_source(captures->bindings[i].source, atom)) {
            *slot = captures->bindings[i].register_index;
            return true;
        }
    }
    /* Captures are initialized before the first instruction. An earlier
       inlined call may already use a returned temporary register. */
    const uint8_t next = compiler->next_local < compiler->temporary_end
        ? compiler->temporary_end : compiler->next_local;
    if (captures->count == SXML_SCALAR_MAX_CAPTURES || next >= compiler->first_constant) {
        return false;
    }
    *slot = next;
    compiler->next_local = (uint8_t)(next + 1);
    compiler->captured_registers |= UINT32_C(1) << *slot;
    if (atom.atom_kind == SXML_IR_ATOM_KIND_SLOT) {
        compiler->region_slots[*slot] = atom.slot;
    }
    captures->bindings[captures->count++] = (sxml_scalar_loop_capture){.source = atom, .register_index = *slot};
    return true;
}

typedef struct scalar_literal {
    int64_t bits;
    bool is_boolean;
    bool was_promoted;
} scalar_literal;

static bool load_literal(scalar_compiler *compiler, scalar_literal literal, uint8_t *slot) {
    for (uint8_t existing = compiler->first_constant; existing < SXML_SCALAR_MAX_SLOTS; ++existing) {
        if (compiler->constants[existing] == literal.bits &&
            (((compiler->constant_booleans >> existing) & 1U) != 0) == literal.is_boolean &&
            (((compiler->promoted_constants >> existing) & 1U) != 0) == literal.was_promoted) {
            *slot = existing;
            return true;
        }
    }
    /* A literal is likewise initialized before any inlined call. */
    if (compiler->next_local == compiler->first_constant ||
        compiler->temporary_end >= compiler->first_constant) {
        return false;
    }
    *slot = --compiler->first_constant;
    compiler->constants[*slot] = literal.bits;
    compiler->constant_booleans |= (uint32_t)literal.is_boolean << *slot;
    compiler->promoted_constants |= (uint32_t)literal.was_promoted << *slot;
    return true;
}

static bool load_operand(scalar_compiler *compiler, scalar_reader reader, sxml_ir_atom atom,
                         uint8_t *slot) {
    const bool uses_region_slots = compiler->maps_region && reader.inline_local == 0;
    if (atom.atom_kind == SXML_IR_ATOM_KIND_SLOT && atom.slot.value != 0) {
        if (reads(atom, reader.row)) {
            return false;
        }
        const uint32_t binding = uses_region_slots ? region_register(compiler, atom.slot) : atom.slot.value;
        if (binding == 0 && uses_region_slots) {
            return load_loop_capture(compiler, atom, slot);
        }
        const uint32_t available = reader.values | (uses_region_slots ? compiler->captured_registers : 0);
        if (binding == 0 || binding >= SXML_SCALAR_MAX_SLOTS ||
            (available & (UINT32_C(1) << binding)) == 0) {
            return false;
        }
        *slot = register_of(reader, (uint8_t)binding);
        compiler->reads_first_parameter |= *slot == 1;
        return true;
    }
    if (atom.atom_kind == SXML_IR_ATOM_KIND_GLOBAL_VARIABLE && uses_region_slots) {
        return load_loop_capture(compiler, atom, slot);
    }
    if (atom.atom_kind != SXML_IR_ATOM_KIND_CONSTANT) {
        return false;
    }
    const sxml_item item = sxml_ir_unit_get_constant(compiler->function->unit, atom.constant).content;
    if (compiler->maps_doubles) {
        double value;
        if (!sxml_operator_read_promoted_double(compiler->function->unit->item_heap, item, &value)) {
            return false;
        }
        int64_t bits;
        _Static_assert(sizeof(bits) == sizeof(double), "Double constants fit scalar registers");
        memcpy(&bits, &value, sizeof(bits));
        return load_literal(compiler, (scalar_literal){.bits = bits,
            .was_promoted = item.representation != SXML_ITEM_REPRESENTATION_DOUBLE}, slot);
    }
    const bool is_boolean = item.representation == SXML_ITEM_REPRESENTATION_BOOLEAN &&
                            item.type_or_node_index == SXML_TYPE_XS_BOOLEAN;
    if (!is_boolean && (item.representation != SXML_ITEM_REPRESENTATION_INTEGER ||
        sxml_item_get_type_annotation(item).index != SXML_TYPE_XS_INTEGER)) {
        return false;
    }
    int64_t value;
    if (is_boolean) {
        sxml_atomic_datum datum;
        if (sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK) {
            return false;
        }
        value = datum.datum_details.boolean;
    } else {
        value = item.payload.integer;
    }
    return load_literal(compiler, (scalar_literal){.bits = value, .is_boolean = is_boolean}, slot);
}

static const sxml_ir_expression *get_expression(const scalar_compiler *compiler,
                                                 sxml_ir_expression_index index) {
    return sxml_ir_unit_get_expression(compiler->function->unit, index);
}

static bool is_binding(const sxml_ir_expression *expression) {
    return expression->expression_kind == SXML_IR_EXPRESSION_KIND_LET &&
           !expression->let.is_deferred && !expression->let.is_content &&
           expression->let.variable.value != 0;
}

static bool uses_direct_input(const sxml_ir_expression *expression) {
    return expression->deferred_input.value == 0;
}

/* Read one named axis from the node parameter. Leave both sequence slots
   outside the scalar register set; any later reference to either bails. */
static bool take_path(const sxml_ir_unit *unit, sxml_ir_slot focus, bool attributes_only,
                      const sxml_ir_expression *binding,
                      sxml_forward_path_step *step, sxml_ir_slot *value,
                      sxml_ir_expression_index *tail) {
    sxml_forward_path path;
    if (!sxml_ir_describe_forward_path(unit, binding->let.bound_expression, focus, &path) ||
        path.count != 1 || path.steps[0].name.index == 0 ||
        (attributes_only && path.steps[0].axis != SXML_AXIS_ATTRIBUTE)) {
        return false;
    }
    *step = path.steps[0];
    *value = binding->let.variable;
    *tail = binding->let.body;
    const sxml_ir_expression *order_binding = sxml_ir_unit_get_expression(unit, *tail);
    if (is_binding(order_binding)) {
        const sxml_ir_expression *order = sxml_ir_unit_get_expression(unit, order_binding->let.bound_expression);
        if (order->expression_kind == SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER &&
            uses_direct_input(order) && reads(order->document_order.input, *value)) {
            *value = order_binding->let.variable;
            *tail = order_binding->let.body;
        }
    }
    return true;
}

bool sxml_describe_attribute_string_projection(const sxml_ir_function *owner,
                                                const sxml_scalar_loop_request *loop,
                                                sxml_name_identifier *name) {
    const sxml_ir_unit *unit = owner->unit;
    const sxml_ir_expression *binding = sxml_ir_unit_get_expression(unit, loop->body);
    sxml_forward_path_step step;
    sxml_ir_slot value;
    sxml_ir_expression_index tail;
    if (!is_binding(binding) || !uses_direct_input(binding) ||
        !take_path(unit, loop->focus.context_value, true, binding, &step, &value, &tail)) {
        return false;
    }
    const sxml_ir_expression *call = sxml_ir_unit_get_expression(unit, tail);
    if (is_binding(call)) {
        const sxml_ir_expression *check = sxml_ir_unit_get_expression(unit, call->let.bound_expression);
        if (check->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE || !uses_direct_input(check) ||
            check->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
            check->coercion.sequence_type.item_type.index != SXML_TYPE_ITEM ||
            check->coercion.sequence_type.occurrence != SXML_OCCURRENCE_ZERO_OR_ONE ||
            !reads(check->coercion.value, value)) {
            return false;
        }
        value = call->let.variable;
        call = sxml_ir_unit_get_expression(unit, call->let.body);
    }
    if (call->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL || !uses_direct_input(call) ||
        call->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
        return false;
    }
    const sxml_ir_atom_view arguments = sxml_ir_unit_get_atoms(unit, call->static_call.arguments);
    if (arguments.atom_count != 1 || !reads(arguments.atoms[0], value)) {
        return false;
    }
    const sxml_native_function *target = call->static_call.target.native_function;
    for (size_t i = 0; i < sxml_function_library_string.native_function_count; ++i) {
        if (target == &sxml_function_library_string.native_functions[i] &&
            sxml_byte_view_equals(target->local_name, SXML_BYTE_VIEW_FROM_LITERAL("string"))) {
            *name = step.name;
            return true;
        }
    }
    return false;
}

static bool integer_attribute(scalar_compiler *compiler, sxml_forward_path_step step,
                              const sxml_ir_expression *cast, sxml_ir_slot input,
                              uint8_t output) {
    if (step.axis != SXML_AXIS_ATTRIBUTE || cast->expression_kind != SXML_IR_EXPRESSION_KIND_CAST ||
        !uses_direct_input(cast) || cast->cast.target_type.index != SXML_TYPE_XS_INTEGER ||
        !reads(cast->cast.value, input)) {
        return false;
    }
    sxml_scalar_instruction *instruction = emit(compiler, SXML_SCALAR_CAST_ATTRIBUTE, output);
    if (instruction == NULL) {
        return false;
    }
    instruction->operand.name = step.name;
    compiler->uses_node = true;
    return true;
}

static bool is_builtin_sum(const sxml_ir_expression *expression) {
    if (expression->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
        !uses_direct_input(expression) ||
        expression->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
        return false;
    }
    const sxml_native_function *target = expression->static_call.target.native_function;
    if (!sxml_byte_view_equals(target->local_name, SXML_BYTE_VIEW_FROM_LITERAL("sum"))) {
        return false;
    }
    for (size_t i = 0; i < sxml_function_library_numeric.native_function_count; ++i) {
        if (target == &sxml_function_library_numeric.native_functions[i]) {
            return true;
        }
    }
    return false;
}

static bool accepts_child(const sxml_ir_unit *unit, const sxml_ir_coercion *coercion,
                           sxml_ir_slot focus, sxml_name_identifier name) {
    if (coercion->role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
        !reads(coercion->value, focus) ||
        (coercion->sequence_type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) == 0) {
        return false;
    }
    sxml_type_description description;
    if (sxml_type_registry_describe_type(sxml_item_heap_get_type_registry(unit->item_heap),
            coercion->sequence_type.item_type, &description) != SXML_STATUS_OK ||
        description.variety != SXML_TYPE_VARIETY_NODE_TEST) {
        return false;
    }
    const sxml_node_test *test = &description.variety_details.node_test;
    return test->node_kind == SXML_NODE_KIND_ELEMENT && !test->is_schema_declaration &&
           test->type_annotation.index == SXML_TYPE_NONE &&
           (test->name_test.name_test_kind == SXML_NAME_TEST_KIND_ANY_NAME ||
            (test->name_test.name_test_kind == SXML_NAME_TEST_KIND_EXPANDED_NAME &&
             test->name_test.expanded_name.index == name.index));
}

static bool take_child_sum(scalar_compiler *compiler, scalar_reader reader,
                           sxml_forward_path_step step, sxml_ir_slot children,
                           sxml_ir_expression_index *tail, uint8_t *destination) {
    if (compiler->folds_children) {
        return false;
    }
    const sxml_ir_expression *map_binding = get_expression(compiler, *tail);
    if (step.axis != SXML_AXIS_CHILD || !is_binding(map_binding)) {
        return false;
    }
    const sxml_ir_expression *map = get_expression(compiler, map_binding->let.bound_expression);
    if (map->expression_kind != SXML_IR_EXPRESSION_KIND_MAP || !uses_direct_input(map) ||
        map->item_demand != 0 ||
        map->map.flags != 0 || !reads(map->map.input, children) ||
        map->map.focus.context_position.value != 0 || map->map.focus.context_size.value != 0) {
        return false;
    }
    const sxml_ir_unit *unit = compiler->function->unit;
    const sxml_ir_expression *recursive = get_expression(compiler, map->map.body);
    sxml_ir_slot child_argument = map->map.focus.context_value;
    if (is_binding(recursive) && uses_direct_input(recursive)) {
        const sxml_ir_expression *convert = get_expression(compiler, recursive->let.bound_expression);
        if (convert->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE ||
            !uses_direct_input(convert) || !accepts_child(unit, &convert->coercion, child_argument, step.name)) {
            return false;
        }
        child_argument = recursive->let.variable;
        recursive = get_expression(compiler, recursive->let.body);
    }
    if (recursive->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL || !uses_direct_input(recursive) ||
        recursive->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION ||
        recursive->static_call.target.function.value != compiler->index.value) {
        return false;
    }
    const sxml_ir_atom_view call = sxml_ir_unit_get_atoms(unit, recursive->static_call.arguments);
    if (call.atom_count != compiler->function->parameter_count ||
        !reads(call.atoms[0], child_argument)) {
        return false;
    }

    const sxml_ir_expression *coerce_binding = get_expression(compiler, map_binding->let.body);
    if (!is_binding(coerce_binding)) {
        return false;
    }
    const sxml_ir_expression *coerce = get_expression(compiler, coerce_binding->let.bound_expression);
    if (coerce->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE || !uses_direct_input(coerce) ||
        coerce->item_demand != 0 ||
        !reads(coerce->coercion.value, map_binding->let.variable) ||
        coerce->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
        coerce->coercion.sequence_type.item_type.index != SXML_TYPE_XS_ANY_ATOMIC_TYPE ||
        coerce->coercion.sequence_type.occurrence != SXML_OCCURRENCE_ZERO_OR_MORE) {
        return false;
    }

    const sxml_ir_expression *sum = get_expression(compiler, coerce_binding->let.body);
    *tail = (sxml_ir_expression_index){0};
    if (is_binding(sum)) {
        *destination = (uint8_t)sum->let.variable.value;
        *tail = sum->let.body;
        sum = get_expression(compiler, sum->let.bound_expression);
    }
    if (!is_builtin_sum(sum)) {
        return false;
    }
    const sxml_ir_atom_view arguments = sxml_ir_unit_get_atoms(unit, sum->static_call.arguments);
    if (arguments.atom_count != 1 || !reads(arguments.atoms[0], coerce_binding->let.variable)) {
        return false;
    }

    uint8_t registers[SXML_SCALAR_MAX_PARAMETERS - 1] = {0};
    for (size_t i = 1; i < call.atom_count; ++i) {
        if (!load_operand(compiler, reader, call.atoms[i], &registers[i - 1])) {
            return false;
        }
    }
    sxml_scalar_instruction *instruction = emit(compiler, SXML_SCALAR_SUM_CHILDREN, *destination);
    if (instruction == NULL) {
        return false;
    }
    instruction->operand.name = step.name;
    instruction->left = registers[0];
    instruction->right = registers[1];
    instruction->operation = registers[2];
    compiler->folds_children = true;
    compiler->uses_node = true;
    return true;
}

static bool compile_binary(scalar_compiler *compiler, scalar_reader reader, const sxml_ir_binary *binary,
                           uint8_t output) {
    sxml_scalar_opcode opcode = SXML_SCALAR_ARITHMETIC;
    uint8_t operation;
    switch ((unsigned)binary->operator) {
    case SXML_IR_BINARY_OPERATOR_ADD: operation = SXML_ARITHMETIC_OPERATOR_ADD; break;
    case SXML_IR_BINARY_OPERATOR_SUBTRACT: operation = SXML_ARITHMETIC_OPERATOR_SUBTRACT; break;
    case SXML_IR_BINARY_OPERATOR_MULTIPLY: operation = SXML_ARITHMETIC_OPERATOR_MULTIPLY; break;
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
        if (!compiler->maps_doubles) {
            return false;
        }
        operation = SXML_ARITHMETIC_OPERATOR_DIVIDE;
        break;
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
        operation = SXML_ARITHMETIC_OPERATOR_INTEGER_DIVIDE;
        break;
    case SXML_IR_BINARY_OPERATOR_MODULO: operation = SXML_ARITHMETIC_OPERATOR_MODULO; break;
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
        opcode = SXML_SCALAR_COMPARE;
        operation = (uint8_t)binary->operator;
        break;
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
        /* For singleton operands of the same scalar type both operator
           families compare that one pair. The families have the same order. */
        opcode = SXML_SCALAR_COMPARE;
        operation = (uint8_t)(SXML_IR_BINARY_OPERATOR_VALUE_EQUAL +
                             (binary->operator - SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL));
        break;
    default:
        return false;
    }
    if (compiler->maps_doubles && (opcode != SXML_SCALAR_ARITHMETIC ||
        operation == SXML_ARITHMETIC_OPERATOR_INTEGER_DIVIDE || operation == SXML_ARITHMETIC_OPERATOR_MODULO)) {
        return false;
    }
    uint8_t left, right;
    if (!load_operand(compiler, reader, binary->left_operand, &left) ||
        !load_operand(compiler, reader, binary->right_operand, &right)) {
        return false;
    }
    sxml_scalar_instruction *instruction = emit(compiler, opcode, output);
    if (instruction == NULL) {
        return false;
    }
    instruction->left = left;
    instruction->right = right;
    instruction->operation = operation;
    return true;
}

static sxml_scalar_opcode scalar_coercion(const sxml_ir_coercion *coercion) {
    if ((coercion->role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT &&
         coercion->role != SXML_IR_COERCION_ROLE_FUNCTION_RESULT) ||
        (coercion->sequence_type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) == 0) {
        return SXML_SCALAR_COPY;
    }
    if (coercion->sequence_type.item_type.index == SXML_TYPE_XS_INTEGER) {
        return SXML_SCALAR_CHECK_INTEGER;
    }
    if (coercion->sequence_type.item_type.index == SXML_TYPE_XS_BOOLEAN) {
        return SXML_SCALAR_CHECK_BOOLEAN;
    }
    return SXML_SCALAR_COPY;
}

static bool compile_unary(scalar_compiler *compiler, scalar_reader reader,
                          const sxml_ir_unary *unary, uint8_t output) {
    uint8_t source;
    if (!load_operand(compiler, reader, unary->operand, &source)) {
        return false;
    }
    if (unary->operator == SXML_IR_UNARY_OPERATOR_PLUS) {
        sxml_scalar_instruction *instruction = emit(compiler, SXML_SCALAR_CHECK_INTEGER, output);
        if (instruction == NULL) {
            return false;
        }
        instruction->left = source;
        return true;
    }
    uint8_t zero;
    if (!load_literal(compiler, (scalar_literal){0}, &zero)) {
        return false;
    }
    sxml_scalar_instruction *instruction = emit(compiler, SXML_SCALAR_ARITHMETIC, output);
    if (instruction == NULL) {
        return false;
    }
    instruction->left = zero;
    instruction->right = source;
    instruction->operation = SXML_ARITHMETIC_OPERATOR_SUBTRACT;
    return true;
}

/* A result coercion to the exact scalar type can check the final return
   once. In particular it need not hold up the caller's tail position. */
static sxml_scalar_opcode take_result_coercion(const scalar_compiler *compiler,
                                               scalar_reader *reader) {
    const sxml_ir_expression *outer = get_expression(compiler, reader->index);
    if (!is_binding(outer) || !uses_direct_input(outer)) {
        return SXML_SCALAR_COPY;
    }
    const sxml_ir_expression *check = get_expression(compiler, outer->let.body);
    if (check->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE ||
        !uses_direct_input(check) || check->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_RESULT ||
        !reads(check->coercion.value, outer->let.variable)) {
        return SXML_SCALAR_COPY;
    }
    const sxml_scalar_opcode opcode = scalar_coercion(&check->coercion);
    if (opcode != SXML_SCALAR_COPY) {
        reader->index = outer->let.bound_expression;
    }
    return opcode;
}

static bool emit_result_check(scalar_compiler *compiler, sxml_scalar_opcode opcode, uint8_t output) {
    if (opcode == SXML_SCALAR_COPY) {
        return true;
    }
    sxml_scalar_instruction *check = emit(compiler, opcode, output);
    if (check == NULL) {
        return false;
    }
    check->left = output;
    return true;
}

static bool compile_expression(scalar_compiler *compiler, scalar_reader reader,
                                uint8_t output, unsigned fuel);

/* Link a previously compiled leaf once its body is large enough that
   duplicating it at each call site exhausts the scalar instruction budget. */
static bool can_link_scalar_helper(const scalar_compiler *compiler, const sxml_ir_function *callee) {
    const sxml_scalar_plan *plan = callee->scalar_plan;
    return !compiler->maps_region && compiler->function->function_name.index != 0 &&
           compiler->function->captured_variables.atom_count == 0 &&
           callee != compiler->function && callee->defining_function.value == 0 &&
           callee->captured_variables.atom_count == 0 && callee->parameter_count <= 3 &&
           plan != NULL && !plan->scans_tree && !plan->restarts && plan->helper_cost == 0 &&
           plan->instruction_count >= 8;
}

static bool emit_scalar_call(scalar_compiler *compiler, scalar_reader reader,
                             const sxml_ir_static_call *call, uint8_t output) {
    const sxml_ir_function *callee = sxml_ir_unit_get_function(compiler->function->unit, call->target.function);
    const sxml_ir_atom_view arguments = sxml_ir_unit_get_atoms(callee->unit, call->arguments);
    if (arguments.atom_count != callee->parameter_count) {
        return false;
    }
    uint8_t inputs[3] = {0};
    for (size_t index = 0; index < arguments.atom_count; ++index) {
        if (!load_operand(compiler, reader, arguments.atoms[index], &inputs[index])) {
            return false;
        }
    }
    sxml_scalar_instruction *instruction = emit(compiler, SXML_SCALAR_CALL, output);
    if (instruction == NULL) {
        return false;
    }
    instruction->left = inputs[0];
    instruction->right = inputs[1];
    instruction->operation = inputs[2];
    instruction->operand.function = call->target.function;
    compiler->helper_cost += callee->scalar_plan->instruction_count;
    const unsigned depth = (unsigned)compiler->inline_depth + 1U + callee->scalar_plan->maximum_inline_depth;
    if (depth > compiler->maximum_inline_depth) {
        compiler->maximum_inline_depth = (uint8_t)depth;
    }
    return true;
}

/* Callee parameters refer to the caller's registers. Scope-local bindings
   get a temporary range disjoint from live caller values and literals. */
static bool compile_inline_call(scalar_compiler *compiler, scalar_reader reader,
                                 const sxml_ir_static_call *call, uint8_t output, unsigned fuel) {
    if (compiler->inline_depth == SXML_SCALAR_MAX_INLINE_DEPTH) {
        return false;
    }
    for (uint8_t i = 0; i < compiler->inline_depth; ++i) {
        if (compiler->inlined[i].value == call->target.function.value) {
            return false;
        }
    }
    const sxml_ir_unit *unit = compiler->function->unit;
    const sxml_ir_function *callee = sxml_ir_unit_get_function(unit, call->target.function);
    const sxml_ir_atom_view arguments = sxml_ir_unit_get_atoms(unit, call->arguments);
    if (callee == NULL || callee->captured_variables.atom_count != 0 ||
        callee->defining_function.value != 0 || callee->parameter_count != arguments.atom_count ||
        callee->parameter_count > SXML_SCALAR_MAX_PARAMETERS ||
        callee->slot_count < callee->parameter_count || callee->slot_count >= SXML_SCALAR_MAX_SLOTS) {
        return false;
    }
    const uint8_t local_count = (uint8_t)(callee->slot_count - callee->parameter_count);
    scalar_reader body = {
        .values = (UINT32_C(1) << (callee->parameter_count + 1)) - 2,
        .index = callee->body,
        .parameter_count = (uint8_t)callee->parameter_count};
    for (size_t i = 0; i < arguments.atom_count; ++i) {
        if (reader.row.value != 0 && reads(arguments.atoms[i], reader.row)) {
            if (body.row.value != 0) {
                return false;
            }
            body.row.value = (uint32_t)i + 1;
            body.values &= ~(UINT32_C(1) << body.row.value);
        } else if (!load_operand(compiler, reader, arguments.atoms[i], &body.parameters[i])) {
            return false;
        }
    }
    const uint8_t local = compiler->next_local;
    if (local + local_count > compiler->first_constant) {
        return false;
    }
    body.inline_local = local;
    compiler->next_local = local + local_count;
    if (compiler->next_local > compiler->temporary_end) {
        compiler->temporary_end = compiler->next_local;
    }
    compiler->inlined[compiler->inline_depth++] = call->target.function;
    if (compiler->inline_depth > compiler->maximum_inline_depth) {
        compiler->maximum_inline_depth = compiler->inline_depth;
    }
    const sxml_scalar_opcode check = take_result_coercion(compiler, &body);
    const bool success = compile_expression(compiler, body, output, fuel) &&
                         emit_result_check(compiler, check, output);
    compiler->inline_depth -= 1;
    compiler->next_local = local;
    return success;
}

/* The packed input proves that the row is one stored XML node. */
static bool binds_row(const scalar_compiler *compiler, scalar_reader reader,
                      const sxml_ir_expression *binding) {
    if (reader.row.value == 0) {
        return false;
    }
    const sxml_ir_expression *check = get_expression(compiler, binding->let.bound_expression);
    if (check->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE || !uses_direct_input(check) ||
        check->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
        !reads(check->coercion.value, reader.row)) {
        return false;
    }
    const sxml_sequence_type type = check->coercion.sequence_type;
    return (type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) != 0 &&
           (type.item_type.index == SXML_TYPE_ITEM || type.item_type.index == SXML_TYPE_NODE ||
            type.item_type.index == SXML_TYPE_GENERIC_NODE ||
            (type.item_type.index == SXML_TYPE_ELEMENT_NODE && compiler->maps_elements));
}

static bool compile_expression(scalar_compiler *compiler, scalar_reader reader,
                                uint8_t output, unsigned fuel) {
    if (fuel == 0) {
        return false;
    }
    const sxml_ir_expression *value = get_expression(compiler, reader.index);
    if (!uses_direct_input(value)) {
        return false;
    }
    if (compiler->maps_doubles && value->expression_kind != SXML_IR_EXPRESSION_KIND_LET &&
        value->expression_kind != SXML_IR_EXPRESSION_KIND_ATOM &&
        value->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY) {
        return false;
    }
    const bool uses_region_slots = compiler->maps_region && reader.inline_local == 0;
    switch ((unsigned)value->expression_kind) {
    case SXML_IR_EXPRESSION_KIND_LET: {
        if (!is_binding(value) ||
            (!uses_region_slots && value->let.variable.value >= SXML_SCALAR_MAX_SLOTS)) {
            return false;
        }
        if (binds_row(compiler, reader, value)) {
            reader.row = value->let.variable;
            reader.index = value->let.body;
            return compile_expression(compiler, reader, output, fuel - 1);
        }
        sxml_forward_path_step step;
        sxml_ir_slot slot;
        sxml_ir_expression_index tail;
        const sxml_ir_slot focus = compiler->maps_region ? reader.row : (sxml_ir_slot){.value = 1};
        if (focus.value != 0 && (compiler->maps_region || reader.inline_local == 0) &&
            take_path(compiler->function->unit, focus, compiler->maps_region, value, &step, &slot, &tail)) {
            uint8_t destination = output;
            uint8_t binding = 0;
            if (step.axis == SXML_AXIS_ATTRIBUTE) {
                const sxml_ir_expression *cast = get_expression(compiler, tail);
                tail = (sxml_ir_expression_index){0};
                if (is_binding(cast)) {
                    if (!uses_region_slots && cast->let.variable.value >= SXML_SCALAR_MAX_SLOTS) {
                        return false;
                    }
                    binding = uses_region_slots ? bind_region_register(compiler, cast->let.variable)
                                                : (uint8_t)cast->let.variable.value;
                    if (binding == 0) {
                        return false;
                    }
                    destination = register_of(reader, binding);
                    tail = cast->let.body;
                    cast = get_expression(compiler, cast->let.bound_expression);
                }
                if (!integer_attribute(compiler, step, cast, slot, destination)) {
                    return false;
                }
            } else {
                if (!take_child_sum(compiler, reader, step, slot, &tail, &destination)) {
                    return false;
                }
                binding = destination;
            }
            if (tail.value == 0) {
                return true;
            }
            reader.values |= UINT32_C(1) << binding;
            reader.index = tail;
        } else {
            uint32_t binding = value->let.variable.value;
            if (uses_region_slots) {
                binding = bind_region_register(compiler, value->let.variable);
                if (binding == 0) {
                    return false;
                }
            }
            const uint8_t destination = register_of(reader, (uint8_t)binding);
            scalar_reader bound = reader;
            bound.index = value->let.bound_expression;
            bound.in_tail_position = false;
            if (!compile_expression(compiler, bound, destination, fuel - 1)) {
                return false;
            }
            reader.values |= UINT32_C(1) << binding;
            reader.index = value->let.body;
        }
        return compile_expression(compiler, reader, output, fuel - 1);
    }
    case SXML_IR_EXPRESSION_KIND_COERCE:
    case SXML_IR_EXPRESSION_KIND_ATOM: {
        sxml_ir_atom atom;
        sxml_scalar_opcode opcode = SXML_SCALAR_COPY;
        if (value->expression_kind == SXML_IR_EXPRESSION_KIND_COERCE) {
            opcode = scalar_coercion(&value->coercion);
            if (opcode == SXML_SCALAR_COPY) {
                return false;
            }
            atom = value->coercion.value;
        } else {
            atom = value->atom;
        }
        uint8_t source;
        if (!load_operand(compiler, reader, atom, &source)) {
            return false;
        }
        sxml_scalar_instruction *copy = emit(compiler, opcode, output);
        if (copy == NULL) {
            return false;
        }
        copy->left = source;
        return true;
    }
    case SXML_IR_EXPRESSION_KIND_BINARY:
        return compile_binary(compiler, reader, &value->binary, output);
    case SXML_IR_EXPRESSION_KIND_UNARY:
        return compile_unary(compiler, reader, &value->unary, output);
    case SXML_IR_EXPRESSION_KIND_STATIC_CALL: {
        if (value->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION) {
            return false;
        }
        if (compiler->maps_region || value->static_call.target.function.value != compiler->index.value) {
            const sxml_ir_function *callee = sxml_ir_unit_get_function(compiler->function->unit,
                value->static_call.target.function);
            if (callee != NULL && can_link_scalar_helper(compiler, callee)) {
                return emit_scalar_call(compiler, reader, &value->static_call, output);
            }
            return compile_inline_call(compiler, reader, &value->static_call, output, fuel - 1);
        }
        if (!reader.in_tail_position) {
            return false;
        }
        const sxml_ir_atom_view call =
            sxml_ir_unit_get_atoms(compiler->function->unit, value->static_call.arguments);
        if (call.atom_count != compiler->function->parameter_count) {
            return false;
        }
        uint8_t inputs[SXML_SCALAR_MAX_PARAMETERS];
        for (size_t i = 0; i < call.atom_count; ++i) {
            if (!load_operand(compiler, reader, call.atoms[i], &inputs[i])) {
                return false;
            }
        }
        sxml_scalar_instruction *restart = emit(compiler, SXML_SCALAR_RESTART, 0);
        if (restart == NULL) {
            return false;
        }
        memcpy(restart->operand.arguments, inputs, call.atom_count);
        compiler->restarts = true;
        return true;
    }
    case SXML_IR_EXPRESSION_KIND_CONDITIONAL: {
        uint8_t condition;
        if (!load_operand(compiler, reader, value->conditional.condition, &condition)) {
            return false;
        }
        sxml_scalar_instruction *branch = emit(compiler, SXML_SCALAR_BRANCH_FALSE, 0);
        if (branch == NULL) {
            return false;
        }
        branch->left = condition;
        reader.index = value->conditional.then_branch;
        if (!compile_expression(compiler, reader, output, fuel - 1)) {
            return false;
        }
        sxml_scalar_instruction *jump = emit(compiler, SXML_SCALAR_JUMP, 0);
        if (jump == NULL) {
            return false;
        }
        branch->right = compiler->instruction_count;
        reader.index = value->conditional.else_branch;
        if (!compile_expression(compiler, reader, output, fuel - 1)) {
            return false;
        }
        jump->right = compiler->instruction_count;
        return true;
    }
    default:
        return false;
    }
}

typedef struct scalar_type_facts {
    uint32_t integers;
    uint32_t booleans;
    bool is_reached;
} scalar_type_facts;

static void merge_scalar_facts(scalar_type_facts *destination, scalar_type_facts facts) {
    if (!destination->is_reached) {
        *destination = facts;
        return;
    }
    destination->integers &= facts.integers;
    destination->booleans &= facts.booleans;
}

/* The physical program has forward edges between instructions. A restart
   begins a new invocation with the same unknown types at its entry. */
static void simplify_scalar_checks(scalar_compiler *compiler) {
    scalar_type_facts incoming[SXML_SCALAR_MAX_INSTRUCTIONS + 1] = {0};
    const uint32_t constants = UINT32_MAX << compiler->first_constant;
    incoming[0] = (scalar_type_facts){.integers = constants & ~compiler->constant_booleans,
        .booleans = compiler->constant_booleans, .is_reached = true};
    uint8_t locations[SXML_SCALAR_MAX_INSTRUCTIONS + 1];
    uint8_t output = 0;
    for (uint8_t index = 0; index < compiler->instruction_count; ++index) {
        sxml_scalar_instruction instruction = compiler->instructions[index];
        locations[index] = output;
        scalar_type_facts facts = incoming[index];
        if (!facts.is_reached) {
            compiler->instructions[output++] = instruction;
            continue;
        }
        const uint32_t source = UINT32_C(1) << instruction.left;
        const uint32_t target = UINT32_C(1) << instruction.output;
        bool is_integer = false;
        bool is_boolean = false;
        switch (instruction.opcode) {
        case SXML_SCALAR_COPY:
            is_integer = (facts.integers & source) != 0;
            is_boolean = (facts.booleans & source) != 0;
            break;
        case SXML_SCALAR_CHECK_INTEGER:
        case SXML_SCALAR_CHECK_BOOLEAN:
            is_integer = instruction.opcode == SXML_SCALAR_CHECK_INTEGER;
            is_boolean = !is_integer;
            if (((is_integer ? facts.integers : facts.booleans) & source) != 0) {
                instruction.opcode = SXML_SCALAR_COPY;
            }
            break;
        case SXML_SCALAR_CAST_ATTRIBUTE:
        case SXML_SCALAR_ARITHMETIC:
        case SXML_SCALAR_SUM_CHILDREN:
            is_integer = true;
            break;
        case SXML_SCALAR_COMPARE:
            is_boolean = true;
            break;
        case SXML_SCALAR_BRANCH_FALSE:
            merge_scalar_facts(&incoming[instruction.right], facts);
            merge_scalar_facts(&incoming[index + 1], facts);
            compiler->instructions[output++] = instruction;
            continue;
        case SXML_SCALAR_JUMP:
            merge_scalar_facts(&incoming[instruction.right], facts);
            compiler->instructions[output++] = instruction;
            continue;
        case SXML_SCALAR_CALL:
            break;
        case SXML_SCALAR_RESTART:
        case SXML_SCALAR_RETURN:
            compiler->instructions[output++] = instruction;
            continue;
        }
        facts.integers = (facts.integers & ~target) | (is_integer ? target : 0);
        facts.booleans = (facts.booleans & ~target) | (is_boolean ? target : 0);
        merge_scalar_facts(&incoming[index + 1], facts);
        if (instruction.opcode != SXML_SCALAR_COPY || instruction.left != instruction.output) {
            compiler->instructions[output++] = instruction;
        }
    }
    locations[compiler->instruction_count] = output;
    compiler->instruction_count = output;
    for (uint8_t index = 0; index < output; ++index) {
        sxml_scalar_instruction *instruction = &compiler->instructions[index];
        if (instruction->opcode == SXML_SCALAR_BRANCH_FALSE || instruction->opcode == SXML_SCALAR_JUMP) {
            instruction->right = locations[instruction->right];
        }
    }
}

static sxml_status store_scalar_plan(sxml_allocator allocator, scalar_compiler *compiler,
                                     bool preserves_call_depth, sxml_scalar_plan **result) {
    if (!compiler->maps_doubles) {
        simplify_scalar_checks(compiler);
    }
    for (uint8_t index = 1; index < compiler->instruction_count; ++index) {
        sxml_scalar_instruction *compare = &compiler->instructions[index - 1];
        const sxml_scalar_instruction branch = compiler->instructions[index];
        if (compare->opcode == SXML_SCALAR_COMPARE && branch.opcode == SXML_SCALAR_BRANCH_FALSE &&
            compare->output == branch.left) {
            compare->operand.comparison_false_target = branch.right;
        }
    }
    const size_t instruction_bytes = compiler->instruction_count * sizeof(*compiler->instructions);
    const uint8_t constant_count = (uint8_t)(SXML_SCALAR_MAX_SLOTS - compiler->first_constant);
    const size_t constant_bytes = constant_count * sizeof(*compiler->constants);
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_scalar_plan) + instruction_bytes + constant_bytes,
                                  .alignment = alignof(sxml_scalar_plan)}, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_scalar_plan *plan = memory;
    plan->instruction_count = compiler->instruction_count;
    plan->first_constant = compiler->first_constant;
    plan->constant_count = constant_count;
    plan->maximum_inline_depth = compiler->maximum_inline_depth;
    plan->constant_booleans = compiler->constant_booleans;
    plan->promoted_constants = compiler->promoted_constants;
    plan->scans_tree = compiler->uses_node;
    plan->preserves_call_depth = preserves_call_depth;
    plan->has_branches = compiler->has_branches;
    plan->restarts = compiler->restarts;
    plan->helper_cost = compiler->helper_cost;
    memcpy(plan->instructions, compiler->instructions, instruction_bytes);
    memcpy(plan->instructions + plan->instruction_count,
           compiler->constants + compiler->first_constant, constant_bytes);
    *result = plan;
    return SXML_STATUS_OK;
}

sxml_status sxml_compile_scalar_loop(sxml_allocator allocator, const sxml_ir_function *owner,
                                     const sxml_scalar_loop_request *loop,
                                     sxml_scalar_loop_captures *captures, sxml_scalar_plan **plan) {
    *plan = NULL;
    captures->count = 0;
    const uint32_t input = loop->focus.context_value.value;
    const uint32_t position = loop->focus.context_position.value;
    if (input == 0 || input > owner->slot_count || position > owner->slot_count ||
        loop->focus.context_size.value != 0 || (loop->maps_doubles && position != 0)) {
        return SXML_STATUS_OK;
    }
    const uint8_t output = 3;
    sxml_stored_node_span nodes;
    const bool maps_tree = sxml_sequence_read_stored_node_span(loop->input, &nodes);
    scalar_compiler compiler = {.function = owner, .first_constant = SXML_SCALAR_MAX_SLOTS,
                               .next_local = output + 1, .maps_region = true,
                               .loop_captures = captures,
                               .maps_elements = maps_tree && nodes.common_kind == SXML_NODE_KIND_ELEMENT,
                               .maps_doubles = loop->maps_doubles};
    compiler.region_slots[1] = loop->focus.context_value;
    compiler.region_slots[2] = loop->focus.context_position;
    const uint32_t values = (maps_tree ? 0 : UINT32_C(2)) |
                            (position == 0 ? 0 : UINT32_C(4));
    const scalar_reader body = {.values = values, .index = loop->body,
                                .row = maps_tree ? loop->focus.context_value : (sxml_ir_slot){0}};
    if (!compile_expression(&compiler, body, output, SXML_SCALAR_MAX_INSTRUCTIONS) ||
        (compiler.uses_node && compiler.reads_first_parameter) ||
        emit(&compiler, SXML_SCALAR_RETURN, output) == NULL) {
        return SXML_STATUS_OK;
    }
    return store_scalar_plan(allocator, &compiler, false, plan);
}

sxml_status sxml_compile_scalar_functions(sxml_ir_unit *unit) {
    for (uint32_t i = 1; i < unit->function_count; ++i) {
        sxml_ir_function *function = &unit->functions[i];
        const bool may_be_callback = function->function_name.index == 0 &&
                                     function->parameter_count <= 2;
        const uint32_t captures = function->captured_variables.atom_count;
        if (function->parameter_count == 0 || function->parameter_count > SXML_SCALAR_MAX_PARAMETERS ||
            function->slot_count >= SXML_SCALAR_MAX_SLOTS - 1 ||
            (captures != 0 && (!may_be_callback || captures > SXML_SCALAR_MAX_CAPTURES)) ||
            (!may_be_callback && (function->defining_function.value != 0 ||
                                  function->function_name.index == 0))) {
            continue;
        }
        const uint8_t output = (uint8_t)(function->slot_count + 1);
        scalar_compiler compiler = {.function = function, .index = {.value = i},
                                   .first_constant = SXML_SCALAR_MAX_SLOTS, .next_local = output + 1};
        const uint32_t values = (UINT32_C(1) << (function->parameter_count + captures + 1)) - 2;
        scalar_reader body = {.values = values, .index = function->body, .in_tail_position = true};
        const sxml_scalar_opcode result_check = take_result_coercion(&compiler, &body);
        if (!compile_expression(&compiler, body, output, SXML_SCALAR_MAX_INSTRUCTIONS) ||
            (captures != 0 && (compiler.uses_node || compiler.restarts)) ||
            (compiler.uses_node && (compiler.reads_first_parameter || compiler.restarts)) ||
            !emit_result_check(&compiler, result_check, output) ||
            emit(&compiler, SXML_SCALAR_RETURN, output) == NULL) {
            continue;
        }
        const sxml_status status = store_scalar_plan(unit->allocator, &compiler,
            compiler.restarts && result_check != SXML_SCALAR_COPY, &function->scalar_plan);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return SXML_STATUS_OK;
}

static void write_scalar_register(sxml_text_form_writer *out, uint8_t slot) {
    sxml_text_form_write_text(out, " r");
    sxml_text_form_write_unsigned(out, slot);
}

static void write_scalar_operands(sxml_text_form_writer *out, const sxml_ir_function *function,
                                  sxml_scalar_instruction instruction) {
    static const char *arithmetic[] = {"+", "-", "*", "div", "idiv", "mod"};
    static const char *comparisons[] = {"eq", "ne", "lt", "le", "gt", "ge"};
    switch (instruction.opcode) {
    case SXML_SCALAR_COPY:
    case SXML_SCALAR_CHECK_INTEGER:
    case SXML_SCALAR_CHECK_BOOLEAN:
        write_scalar_register(out, instruction.left);
        break;
    case SXML_SCALAR_CAST_ATTRIBUTE:
    case SXML_SCALAR_SUM_CHILDREN:
        sxml_text_form_write_text(out, " name#");
        sxml_text_form_write_unsigned(out, instruction.operand.name.index);
        if (instruction.opcode == SXML_SCALAR_SUM_CHILDREN) {
            const uint8_t inputs[] = {instruction.left, instruction.right, instruction.operation};
            for (size_t index = 1; index < function->parameter_count; ++index) {
                write_scalar_register(out, inputs[index - 1]);
            }
        }
        break;
    case SXML_SCALAR_ARITHMETIC:
    case SXML_SCALAR_COMPARE:
        write_scalar_register(out, instruction.left);
        sxml_text_form_write_text(out, " ");
        sxml_text_form_write_text(out, instruction.opcode == SXML_SCALAR_ARITHMETIC
            ? arithmetic[instruction.operation]
            : comparisons[instruction.operation - SXML_IR_BINARY_OPERATOR_VALUE_EQUAL]);
        write_scalar_register(out, instruction.right);
        break;
    case SXML_SCALAR_BRANCH_FALSE:
        write_scalar_register(out, instruction.left);
        sxml_text_form_write_text(out, " -> ");
        sxml_text_form_write_unsigned(out, instruction.right);
        return;
    case SXML_SCALAR_JUMP:
        sxml_text_form_write_text(out, " -> ");
        sxml_text_form_write_unsigned(out, instruction.right);
        return;
    case SXML_SCALAR_RESTART:
        for (size_t index = 0; index < function->parameter_count; ++index) {
            write_scalar_register(out, instruction.operand.arguments[index]);
        }
        sxml_text_form_write_text(out, " -> 0");
        return;
    case SXML_SCALAR_RETURN:
        write_scalar_register(out, instruction.output);
        return;
    case SXML_SCALAR_CALL: {
        const sxml_ir_function *callee = sxml_ir_unit_get_function(function->unit, instruction.operand.function);
        sxml_text_form_write_text(out, " function#");
        sxml_text_form_write_unsigned(out, instruction.operand.function.value);
        const uint8_t inputs[] = {instruction.left, instruction.right, instruction.operation};
        for (size_t index = 0; index < callee->parameter_count; ++index) {
            write_scalar_register(out, inputs[index]);
        }
        break;
    }
    }
    sxml_text_form_write_text(out, " ->");
    write_scalar_register(out, instruction.output);
    if (instruction.opcode == SXML_SCALAR_COMPARE && instruction.operand.comparison_false_target != 0) {
        sxml_text_form_write_text(out, " [single-row fused branch; false -> ");
        sxml_text_form_write_unsigned(out, instruction.operand.comparison_false_target);
        sxml_text_form_write_text(out, "]");
    }
}

bool sxml_write_scalar_functions(const sxml_ir_unit *unit, sxml_text_form_writer *out) {
    static const char *names[] = {"Copy", "CheckInteger", "CheckBoolean", "CastAttribute", "Arithmetic",
        "Compare", "BranchFalse", "Jump", "SumChildren", "Restart", "Return", "CallScalar"};
    bool wrote_plan = false;
    for (uint32_t i = 1; i < unit->function_count; ++i) {
        const sxml_scalar_plan *plan = unit->functions[i].scalar_plan;
        if (plan == NULL) {
            continue;
        }
        wrote_plan = true;
        sxml_text_form_write_text(out, "Scalar register function ");
        sxml_text_form_write_unsigned(out, i);
        sxml_text_form_write_text(out, " (ordinary IR fallback)\n");
        if (plan->maximum_inline_depth != 0) {
            sxml_text_form_write_text(out, plan->helper_cost == 0 ? "Inlined helper depth "
                                                                : "Additional helper depth ");
            sxml_text_form_write_unsigned(out, plan->maximum_inline_depth);
            sxml_text_form_write_text(out, "\n");
        }
        const uint8_t *constants = (const uint8_t *)(plan->instructions + plan->instruction_count);
        for (uint8_t index = 0; index < plan->constant_count; ++index) {
            int64_t value;
            memcpy(&value, constants + index * sizeof(value), sizeof(value));
            const uint8_t slot = plan->first_constant + index;
            sxml_text_form_write_text(out, "Constant");
            write_scalar_register(out, slot);
            sxml_text_form_write_text(out, " = ");
            if ((plan->constant_booleans & (UINT32_C(1) << slot)) != 0) {
                sxml_text_form_write_text(out, value != 0 ? "true()" : "false()");
            } else {
                if (value < 0) {
                    sxml_text_form_write_text(out, "-");
                }
                sxml_text_form_write_unsigned(out, value < 0 ? UINT64_C(0) - (uint64_t)value : (uint64_t)value);
            }
            sxml_text_form_write_text(out, "\n");
        }
        for (size_t pc = 0; pc < plan->instruction_count; ++pc) {
            const sxml_scalar_instruction instruction = plan->instructions[pc];
            sxml_text_form_write_unsigned(out, pc);
            sxml_text_form_write_text(out, " ");
            sxml_text_form_write_text(out, names[instruction.opcode]);
            write_scalar_operands(out, &unit->functions[i], instruction);
            sxml_text_form_write_text(out, "\n");
        }
    }
    return wrote_plan;
}
