#include "scalar_plan_internal.h"

#include "cast_internal.h"
#include "evaluator_internal.h"
#include "memory_internal.h"
#include "operator_internal.h"
#include "tree_internal.h"
#include "xdm_internal.h"

#include <stdalign.h>
#include <string.h>

typedef struct scalar_frame {
    sxml_node_reference node;
    sxml_named_axis_cursor children;
    int64_t values[SXML_SCALAR_MAX_SLOTS];
    uint32_t booleans;
    const sxml_ir_function *caller;
    uint8_t pc;
    bool folding;
} scalar_frame;

typedef struct scalar_stack {
    scalar_frame *frames;
    size_t capacity;
    size_t depth;
} scalar_stack;

typedef struct scalar_value {
    int64_t value;
    bool is_boolean;
} scalar_value;

typedef struct scalar_action {
    const sxml_ir_function *function;
    const sxml_scalar_plan *plan;
    scalar_value captures[SXML_SCALAR_MAX_CAPTURES];
    uint8_t capture_slots[SXML_SCALAR_MAX_CAPTURES];
    uint8_t capture_count;
    bool passes_position;
} scalar_action;

static bool read_value(sxml_item item, scalar_value *value) {
    if (item.representation == SXML_ITEM_REPRESENTATION_BOOLEAN &&
        item.type_or_node_index == SXML_TYPE_XS_BOOLEAN) {
        sxml_atomic_datum datum;
        if (sxml_atomic_item_get_datum(item, &datum) == SXML_STATUS_OK) {
            *value = (scalar_value){datum.datum_details.boolean, true};
            return true;
        }
    } else if (item.representation == SXML_ITEM_REPRESENTATION_INTEGER &&
               sxml_item_get_type_annotation(item).index == SXML_TYPE_XS_INTEGER) {
        *value = (scalar_value){item.payload.integer, false};
        return true;
    }
    return false;
}

static sxml_sequence box_value(scalar_value value) {
    const sxml_item item = value.is_boolean
        ? (value.value == 0 ? sxml_atomic_item_false() : sxml_atomic_item_true())
        : sxml_atomic_item_from_integer(value.value);
    return sxml_sequence_from_item(item);
}

static uint32_t bit(uint8_t slot) {
    return UINT32_C(1) << slot;
}

static void set_value(scalar_frame *frame, uint8_t destination, int64_t value,
                       bool is_boolean) {
    frame->values[destination] = value;
    frame->booleans = (frame->booleans & ~bit(destination)) |
                      (is_boolean ? bit(destination) : 0);
}

static void initialize_registers(const sxml_scalar_plan *plan, scalar_frame *frame) {
    frame->pc = 0;
    frame->caller = NULL;
    frame->folding = false;
    frame->booleans = plan->constant_booleans;
    if (plan->constant_count != 0) {
        memcpy(frame->values + plan->first_constant, plan->instructions + plan->instruction_count,
               plan->constant_count * sizeof(*frame->values));
    }
}

static void initialize_action(const scalar_action *action, scalar_frame *frame) {
    initialize_registers(action->plan, frame);
    for (uint8_t index = 0; index < action->capture_count; ++index) {
        const scalar_value value = action->captures[index];
        set_value(frame, action->capture_slots[index], value.value, value.is_boolean);
    }
}

static bool read_attribute(sxml_node_reference node, sxml_name_identifier name, int64_t *value) {
    sxml_named_axis_cursor cursor;
    sxml_node_reference attribute;
    sxml_byte_view text;
    sxml_arena_named_axis_start(node, SXML_AXIS_ATTRIBUTE, name, &cursor);
    return sxml_arena_named_axis_next(&cursor, &attribute) &&
           sxml_arena_flat_untyped_text(attribute, &text) &&
           sxml_lexical_read_inline_integer(text, value);
}

static bool compare_values(sxml_ir_binary_operator operator, int64_t left, int64_t right) {
    /* The compiler emits only these six value comparisons. */
    switch ((unsigned)operator) {
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL: return left == right;
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL: return left != right;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS: return left < right;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL: return left <= right;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER: return left > right;
    default: return left >= right;
    }
}

static bool grow_stack(sxml_allocator allocator, scalar_stack *stack, scalar_frame *local) {
    const size_t capacity = stack->capacity * 2;
    void *memory = NULL;
    if (sxml_allocator_allocate(allocator,
            (sxml_allocation_request){.byte_count = capacity * sizeof(scalar_frame),
                                      .alignment = alignof(scalar_frame)}, &memory) != SXML_STATUS_OK) {
        return false;
    }
    memcpy(memory, stack->frames, stack->depth * sizeof(scalar_frame));
    if (stack->frames != local) {
        sxml_allocator_release(allocator, stack->frames);
    }
    stack->frames = memory;
    stack->capacity = capacity;
    return true;
}

/* Specialize the dispatch loop for the common plan without a second frame. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
static inline bool run_program(sxml_dynamic_context *context, const sxml_ir_function *function,
                 scalar_stack *stack, scalar_frame *local, uint64_t visit_limit,
                 uint64_t *visited, scalar_value *result, bool uses_helpers) {
    const sxml_scalar_plan *plan = function->scalar_plan;
    scalar_frame *frame = &stack->frames[stack->depth - 1];
    for (;;) {
        const sxml_scalar_instruction instruction = plan->instructions[frame->pc++];
        const uint8_t output = instruction.output;
        const uint8_t left = instruction.left;
        const uint8_t right = instruction.right;
        const uint32_t booleans = frame->booleans;
        int64_t value;
        switch (instruction.opcode) {
        case SXML_SCALAR_COPY:
            set_value(frame, output, frame->values[left], (booleans & bit(left)) != 0);
            break;
        case SXML_SCALAR_CHECK_INTEGER:
            if ((booleans & bit(left)) != 0) {
                return false;
            }
            set_value(frame, output, frame->values[left], false);
            break;
        case SXML_SCALAR_CHECK_BOOLEAN:
            if ((booleans & bit(left)) == 0) {
                return false;
            }
            set_value(frame, output, frame->values[left], true);
            break;
        case SXML_SCALAR_CAST_ATTRIBUTE:
            if (!read_attribute(frame->node, instruction.operand.name, &value)) {
                return false;
            }
            set_value(frame, output, value, false);
            break;
        case SXML_SCALAR_ARITHMETIC:
            if ((booleans & (bit(left) | bit(right))) != 0 ||
                !sxml_integer_operation_fits((sxml_arithmetic_operator)instruction.operation,
                    (sxml_integer_operands){.left_operand = frame->values[left],
                                            .right_operand = frame->values[right]}, &value)) {
                return false;
            }
            set_value(frame, output, value, false);
            break;
        case SXML_SCALAR_COMPARE: {
            if (((booleans >> left) ^ (booleans >> right)) & 1U) {
                return false;
            }
            const bool matches = compare_values((sxml_ir_binary_operator)instruction.operation,
                                                frame->values[left], frame->values[right]);
            set_value(frame, output, matches, true);
            if (instruction.operand.comparison_false_target != 0) {
                frame->pc = matches ? frame->pc + 1 : instruction.operand.comparison_false_target;
            }
            break;
        }
        case SXML_SCALAR_BRANCH_FALSE:
            if (frame->values[left] == 0) {
                frame->pc = right;
            }
            break;
        case SXML_SCALAR_JUMP:
            frame->pc = right;
            break;
        case SXML_SCALAR_SUM_CHILDREN: {
            if (!frame->folding) {
                frame->folding = true;
                set_value(frame, output, 0, false);
                sxml_arena_named_axis_start(frame->node, SXML_AXIS_CHILD, instruction.operand.name,
                                           &frame->children);
            }
            sxml_node_reference child;
            if (!sxml_arena_named_axis_next(&frame->children, &child)) {
                frame->folding = false;
                break;
            }
            if (stack->depth >= context->maximum_evaluation_depth - context->evaluation_depth -
                                    plan->maximum_inline_depth ||
                (stack->depth == stack->capacity && !grow_stack(context->allocator, stack, local))) {
                return false;
            }
            frame = &stack->frames[stack->depth - 1];
            frame->pc -= 1;
            scalar_frame *next = &stack->frames[stack->depth++];
            next->node = child;
            initialize_registers(plan, next);
            const uint8_t inputs[] = {left, right, instruction.operation};
            for (uint8_t slot = 2; slot <= function->parameter_count; ++slot) {
                const uint8_t input = inputs[slot - 2];
                set_value(next, slot, frame->values[input], (booleans & bit(input)) != 0);
            }
            frame = next;
            *visited += 1;
            break;
        }
        case SXML_SCALAR_RESTART: {
            if (*visited >= visit_limit) {
                return false;
            }
            *visited += 1;
            int64_t arguments[SXML_SCALAR_MAX_PARAMETERS];
            uint32_t argument_booleans = 0;
            for (uint8_t i = 0; i < function->parameter_count; ++i) {
                const uint8_t input = instruction.operand.arguments[i];
                arguments[i] = frame->values[input];
                argument_booleans |= ((booleans >> input) & 1U) << (i + 1);
            }
            memcpy(&frame->values[1], arguments, function->parameter_count * sizeof(*arguments));
            frame->booleans = plan->constant_booleans | argument_booleans;
            frame->pc = 0;
            break;
        }
        case SXML_SCALAR_CALL: {
            if (!uses_helpers) {
                return false;
            }
            const sxml_ir_function *callee = sxml_ir_unit_get_function(function->unit, instruction.operand.function);
            if (stack->depth == stack->capacity && !grow_stack(context->allocator, stack, local)) {
                return false;
            }
            frame = &stack->frames[stack->depth - 1];
            scalar_frame *next = &stack->frames[stack->depth++];
            initialize_registers(callee->scalar_plan, next);
            next->caller = function;
            const uint8_t inputs[] = {left, right, instruction.operation};
            for (uint8_t index = 0; index < callee->parameter_count; ++index) {
                const uint8_t source = inputs[index];
                set_value(next, index + 1, frame->values[source], (booleans & bit(source)) != 0);
            }
            function = callee;
            plan = callee->scalar_plan;
            frame = next;
            break;
        }
        case SXML_SCALAR_RETURN: {
            const bool is_boolean = (booleans & bit(output)) != 0;
            if (is_boolean && plan->scans_tree) {
                return false;
            }
            value = frame->values[output];
            if (uses_helpers && frame->caller != NULL) {
                function = frame->caller;
                plan = function->scalar_plan;
                stack->depth -= 1;
                frame = &stack->frames[stack->depth - 1];
                set_value(frame, plan->instructions[frame->pc - 1].output, value, is_boolean);
                break;
            }
            if (--stack->depth == 0) {
                *result = (scalar_value){value, is_boolean};
                return true;
            }
            frame = &stack->frames[stack->depth - 1];
            const uint8_t sum = plan->instructions[frame->pc].output;
            if (!sxml_integer_add_fits(frame->values[sum], value, &frame->values[sum])) {
                return false;
            }
            break;
        }
        }
    }
}

static bool run(sxml_dynamic_context *context, const sxml_ir_function *function,
                 scalar_stack *stack, scalar_frame *local, uint64_t visit_limit,
                 uint64_t *visited, scalar_value *result) {
    if (function->scalar_plan->helper_cost != 0) {
        return run_program(context, function, stack, local, visit_limit, visited, result, true);
    }
    return run_program(context, function, stack, local, visit_limit, visited, result, false);
}

static bool uses_default_frame_limits(const sxml_dynamic_context *context) {
    return context->maximum_evaluation_depth == SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH &&
           context->maximum_frame_slot_count == 0 &&
           context->evaluation_depth < context->maximum_evaluation_depth;
}

bool sxml_evaluate_scalar_function(sxml_dynamic_context *context,
                                    const sxml_scalar_call *call,
                                    sxml_sequence *result) {
    const sxml_ir_function *function = call->function;
    const sxml_sequence *arguments = call->arguments;
    uint64_t budget;
    if (call->captures.sequence_count != function->captured_variables.atom_count ||
        !uses_default_frame_limits(context) || !sxml_dynamic_context_plan_budget(context, &budget)) {
        return false;
    }
    /* Each visit starts one fold or one tail iteration. Bound the
       speculative work so that ordinary IR can still report limits. */
    const sxml_scalar_plan *plan = function->scalar_plan;
    const uint64_t visit_cost = (uint64_t)plan->instruction_count + plan->helper_cost;
    const uint64_t per_visit = 16 + visit_cost * 8;
    uint64_t visit_limit = budget / per_visit;
    const uint32_t available_depth = context->maximum_evaluation_depth - context->evaluation_depth;
    if (available_depth <= plan->maximum_inline_depth) {
        return false;
    }
    const uint32_t remaining_depth = available_depth - plan->maximum_inline_depth;
    if (plan->preserves_call_depth && visit_limit > remaining_depth) {
        visit_limit = remaining_depth;
    }
    if (visit_limit == 0) {
        return false;
    }
    scalar_frame local[16];
    if (plan->scans_tree) {
        sxml_node_reference node;
        if (arguments[0].content.representation != SXML_ITEM_REPRESENTATION_NODE ||
            sxml_item_get_node(arguments[0].content, &node) != SXML_STATUS_OK ||
            node.namespace_number != 0 || !node.tree->is_completed_arena ||
            node.tree->name_pool != sxml_item_heap_get_name_pool(context->item_heap) ||
            node.tree->node_count > visit_limit) {
            return false;
        }
        local[0].node = node;
    }

    initialize_registers(plan, local);
    const uint8_t first_scalar_slot = plan->scans_tree ? 2 : 1;
    for (uint8_t slot = first_scalar_slot; slot <= function->parameter_count; ++slot) {
        scalar_value argument;
        if (!read_value(arguments[slot - 1].content, &argument)) {
            return false;
        }
        set_value(local, slot, argument.value, argument.is_boolean);
    }
    for (size_t i = 0; i < call->captures.sequence_count; ++i) {
        scalar_value capture;
        if (!read_value(call->captures.sequences[i].content, &capture)) {
            return false;
        }
        set_value(local, (uint8_t)(function->parameter_count + i + 1), capture.value, capture.is_boolean);
    }

    scalar_stack stack = {.frames = local, .capacity = sizeof(local) / sizeof(*local), .depth = 1};
    uint64_t visited = 1;
    scalar_value value;
    const bool success = run(context, function, &stack, local, visit_limit, &visited, &value);
    if (stack.frames != local) {
        sxml_allocator_release(context->allocator, stack.frames);
    }
    if (!success || sxml_dynamic_context_charge_steps(
            context, visited * visit_cost) != SXML_STATUS_OK) {
        return false;
    }
    *result = box_value(value);
    return true;
}

/* Single scalar values go through these signatures without coercion. */
static bool accepts_any_scalar(sxml_sequence_type type) {
    return type.item_type.index == SXML_TYPE_ITEM &&
           (type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) != 0;
}

static bool can_read_position(sxml_sequence_type type) {
    return accepts_any_scalar(type) ||
           (type.item_type.index == SXML_TYPE_XS_INTEGER &&
            (type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) != 0);
}

static bool can_return_scalar(sxml_sequence_type type) {
    return accepts_any_scalar(type) ||
           ((type.item_type.index == SXML_TYPE_XS_ANY_ATOMIC_TYPE ||
             type.item_type.index == SXML_TYPE_XS_BOOLEAN) &&
            (type.occurrence & SXML_OCCURRENCE_EXACTLY_ONE) != 0);
}

static bool find_scalar_action(sxml_dynamic_context *context, sxml_item item,
                               bool passes_position, scalar_action *action) {
    for (;;) {
        sxml_function_item_description description;
        sxml_call_signature signature;
        if (sxml_function_item_describe(item, &description) != SXML_STATUS_OK ||
            description.arity == 0 || description.arity > 2 ||
            (!passes_position && description.arity != 2) ||
            sxml_evaluator_describe_call_signature(context, item, &signature) != SXML_STATUS_OK ||
            !signature.has_function_type ||
            signature.parameter_types.sequence_type_count != description.arity ||
            !accepts_any_scalar(signature.parameter_types.sequence_types[0]) ||
            !can_return_scalar(signature.result_type)) {
            return false;
        }
        if (description.arity == 2) {
            const sxml_sequence_type other = signature.parameter_types.sequence_types[1];
            if (!(passes_position ? can_read_position(other) : accepts_any_scalar(other))) {
                return false;
            }
        }
        if (description.body.operations == &sxml_evaluator_function_body_operations) {
            const sxml_ir_function *function = description.body.state;
            const size_t count = description.captured_values.sequence_count;
            if (function->scalar_plan == NULL || function->scalar_plan->helper_cost != 0 ||
                count > SXML_SCALAR_MAX_CAPTURES ||
                count != function->captured_variables.atom_count) {
                return false;
            }
            for (size_t index = 0; index < count; ++index) {
                if (!read_value(description.captured_values.sequences[index].content,
                                &action->captures[index])) {
                    return false;
                }
                action->capture_slots[index] = (uint8_t)(function->parameter_count + index + 1);
            }
            action->function = function;
            action->plan = function->scalar_plan;
            action->capture_count = (uint8_t)count;
            action->passes_position = description.arity == 2;
            return true;
        }
        if (description.body.operations != &sxml_evaluator_coerced_function_body_operations ||
            description.captured_values.sequence_count != 1) {
            return false;
        }
        item = description.captured_values.sequences[0].content;
    }
}

static bool scalar_input_count(sxml_sequence input, uint64_t *count) {
    const sxml_sequence_representation representation = sxml_sequence_get_representation(input);
    if (representation != SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE &&
        representation != SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE &&
        representation != SXML_SEQUENCE_REPRESENTATION_VECTOR &&
        representation != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        return false;
    }
    return sxml_sequence_read_stored_count(input, count);
}

bool sxml_evaluate_scalar_fold_left(const sxml_function_call *call, sxml_sequence *result) {
    sxml_dynamic_context *context = call->dynamic_context;
    uint64_t budget;
    if (context == NULL || !uses_default_frame_limits(context) ||
        !sxml_dynamic_context_plan_budget(context, &budget)) {
        return false;
    }
    const sxml_sequence *arguments = call->arguments.sequences;
    const sxml_sequence input = arguments[0];
    uint64_t count;
    if (!scalar_input_count(input, &count)) {
        return false;
    }
    scalar_value accumulator;
    if (!read_value(arguments[1].content, &accumulator)) {
        return false;
    }
    scalar_action action;
    if (!find_scalar_action(context, arguments[2].content, false, &action)) {
        return false;
    }
    const sxml_ir_function *function = action.function;
    const sxml_scalar_plan *plan = function->scalar_plan;
    if (plan->scans_tree || plan->maximum_inline_depth != 0) {
        return false;
    }
    const uint64_t per_item = 16 + (uint64_t)plan->instruction_count * 8;
    if (count > budget / per_item) {
        return false;
    }

    scalar_frame frame;
    initialize_action(&action, &frame);
    const uint32_t invariant_booleans = frame.booleans;
    scalar_stack stack = {.frames = &frame, .capacity = 1, .depth = 1};
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(input);
    for (uint64_t index = 0; index < count; ++index) {
        sxml_iteration_step item;
        scalar_value input_value;
        if (sxml_sequence_iterator_next(&iterator, NULL, &item) != SXML_STATUS_OK ||
            !item.has_item || !read_value(item.item, &input_value)) {
            return false;
        }
        frame.pc = 0;
        frame.booleans = invariant_booleans;
        set_value(&frame, 1, accumulator.value, accumulator.is_boolean);
        set_value(&frame, 2, input_value.value, input_value.is_boolean);
        stack.depth = 1;
        uint64_t visited = 1;
        if (!run(context, function, &stack, &frame, 1, &visited, &accumulator)) {
            return false;
        }
    }
    if (sxml_dynamic_context_charge_steps(context, count * plan->instruction_count) != SXML_STATUS_OK) {
        return false;
    }
    *result = box_value(accumulator);
    return true;
}

enum { SXML_SCALAR_BATCH_SIZE = 32 };

typedef struct scalar_batch_input {
    const sxml_item *items;
    const int64_t *packed_integers;
    const sxml_stored_node_span *nodes;
    int64_t first;
    int64_t step;
    int64_t modulus;
} scalar_batch_input;

typedef struct batch_register_types {
    uint32_t integers;
    uint32_t booleans;
} batch_register_types;

static void merge_batch_types(batch_register_types *incoming, uint64_t *reached,
                              uint8_t pc, batch_register_types types) {
    const uint64_t marker = UINT64_C(1) << pc;
    if ((*reached & marker) == 0) {
        incoming[pc] = types;
        *reached |= marker;
    } else {
        incoming[pc].integers &= types.integers;
        incoming[pc].booleans &= types.booleans;
    }
}

/* Register types at a merge must hold on every route to the instruction.
   Only forward branches are admitted to this executor. */
static bool is_batch_program(const scalar_action *action, bool predicate) {
    const sxml_scalar_plan *plan = action->plan;
    uint32_t integers = (plan->scans_tree ? 0 : bit(1)) | (action->passes_position ? bit(2) : 0);
    uint32_t booleans = plan->constant_booleans;
    for (uint8_t index = 0; index < action->capture_count; ++index) {
        const uint32_t capture = bit(action->capture_slots[index]);
        if (action->captures[index].is_boolean) {
            booleans |= capture;
        } else {
            integers |= capture;
        }
    }
    for (uint8_t index = 0; index < plan->constant_count; ++index) {
        integers |= bit((uint8_t)(plan->first_constant + index));
    }
    integers &= ~booleans;
    batch_register_types incoming[SXML_SCALAR_MAX_INSTRUCTIONS];
    uint64_t reached = 1;
    if (plan->has_branches) {
        incoming[0] = (batch_register_types){.integers = integers, .booleans = booleans};
    }
    for (uint8_t pc = 0; pc < plan->instruction_count; ++pc) {
        if (plan->has_branches) {
            if ((reached & (UINT64_C(1) << pc)) == 0) {
                continue;
            }
            integers = incoming[pc].integers;
            booleans = incoming[pc].booleans;
        }
        const sxml_scalar_instruction instruction = plan->instructions[pc];
        if (instruction.opcode == SXML_SCALAR_BRANCH_FALSE || instruction.opcode == SXML_SCALAR_JUMP) {
            if (!plan->has_branches || instruction.right <= pc || instruction.right >= plan->instruction_count) {
                return false;
            }
            const batch_register_types types = {.integers = integers, .booleans = booleans};
            merge_batch_types(incoming, &reached, instruction.right, types);
            if (instruction.opcode == SXML_SCALAR_BRANCH_FALSE) {
                if (((integers | booleans) & bit(instruction.left)) == 0) {
                    return false;
                }
                merge_batch_types(incoming, &reached, (uint8_t)(pc + 1), types);
            }
            continue;
        }
        const uint32_t left = bit(instruction.left);
        const uint32_t operands = left | bit(instruction.right);
        bool output_is_boolean = false;
        switch ((unsigned)instruction.opcode) {
        case SXML_SCALAR_COPY:
            if (((integers | booleans) & left) == 0) {
                return false;
            }
            output_is_boolean = (booleans & left) != 0;
            break;
        case SXML_SCALAR_CHECK_INTEGER:
            if ((integers & left) == 0) {
                return false;
            }
            break;
        case SXML_SCALAR_CHECK_BOOLEAN:
            if ((booleans & left) == 0) {
                return false;
            }
            output_is_boolean = true;
            break;
        case SXML_SCALAR_CAST_ATTRIBUTE:
            if (!plan->scans_tree) {
                return false;
            }
            break;
        case SXML_SCALAR_ARITHMETIC:
            if ((integers & operands) != operands) {
                return false;
            }
            break;
        case SXML_SCALAR_COMPARE:
            if ((integers & operands) != operands && (booleans & operands) != operands) {
                return false;
            }
            output_is_boolean = true;
            break;
        case SXML_SCALAR_RETURN:
            return pc + 1 == plan->instruction_count &&
                   ((predicate ? booleans : integers) & bit(instruction.output)) != 0;
        default:
            return false;
        }
        const uint32_t output = bit(instruction.output);
        if (output_is_boolean) {
            booleans |= output;
            integers &= ~output;
        } else {
            integers |= output;
            booleans &= ~output;
        }
        if (plan->has_branches && pc + 1 < plan->instruction_count) {
            merge_batch_types(incoming, &reached, (uint8_t)(pc + 1),
                              (batch_register_types){.integers = integers, .booleans = booleans});
        }
    }
    return false;
}

static bool read_batch_input(sxml_sequence input, scalar_batch_input *batch) {
    sxml_integer_range range;
    if (sxml_sequence_read_integer_range(input, &range)) {
        const bool descending = sxml_sequence_get_representation(input) ==
                                SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE;
        *batch = (scalar_batch_input){.first = descending ? range.last_integer : range.first_integer,
                                      .step = descending ? -1 : 1};
        return true;
    }
    sxml_integer_formula formula;
    if (sxml_sequence_read_integer_formula(input, &formula)) {
        *batch = (scalar_batch_input){.first = formula.numerator.first, .step = formula.numerator.step,
                                      .modulus = formula.modulus};
        return true;
    }
    sxml_atomic_vector vector;
    if (!sxml_sequence_read_atomic_vector(input, &vector) || !vector.all_inline_integers) {
        return false;
    }
    *batch = (scalar_batch_input){.items = vector.items, .packed_integers = vector.packed_integers};
    return true;
}

static bool read_batch_nodes(const sxml_dynamic_context *context, sxml_sequence input,
                              sxml_stored_node_span *nodes) {
    return sxml_sequence_read_stored_node_span(input, nodes) && nodes->tree->is_completed_arena &&
           nodes->tree->name_pool == sxml_item_heap_get_name_pool(context->item_heap);
}

static int64_t range_numerator_at(scalar_batch_input input, uint64_t index) {
    return sxml_integer_progression_at((sxml_integer_progression){.first = input.first, .step = input.step}, index);
}

static int64_t range_item(scalar_batch_input input, uint64_t index) {
    const int64_t numerator = range_numerator_at(input, index);
    return input.modulus == 0 ? numerator : numerator % input.modulus;
}

static bool read_affine_input(const scalar_action *action, scalar_batch_input input, uint64_t count,
                              scalar_frame *constants, sxml_scalar_range_request *request) {
    if (input.items != NULL || input.packed_integers != NULL || input.nodes != NULL) {
        return false;
    }
    initialize_action(action, constants);
    uint32_t fixed = 0;
    for (uint8_t slot = action->plan->first_constant; slot < SXML_SCALAR_MAX_SLOTS; ++slot) {
        fixed |= bit(slot);
    }
    for (uint8_t index = 0; index < action->capture_count; ++index) {
        fixed |= bit(action->capture_slots[index]);
    }
    *request = (sxml_scalar_range_request){.first = input.first,
        .last = range_numerator_at(input, count - 1), .input_modulus = input.modulus, .count = count,
        .fixed_values = constants->values, .fixed_slots = fixed,
        .passes_position = action->passes_position};
    return true;
}

typedef struct scalar_arithmetic_columns {
    size_t count;
    const int64_t *left;
    const int64_t *right;
    int64_t *output;
    bool has_proved_range;
} scalar_arithmetic_columns;

static bool run_arithmetic_batch(sxml_arithmetic_operator operator,
                                  const scalar_arithmetic_columns *columns) {
    const size_t count = columns->count;
    const int64_t *left = columns->left;
    const int64_t *right = columns->right;
    int64_t *output = columns->output;
    if (columns->has_proved_range) {
#define SXML_RUN_PROVEN_BATCH(operation)                     \
        do {                                                  \
            for (size_t index = 0; index < count; ++index) {   \
                output[index] = left[index] operation right[index]; \
            }                                                 \
            return true;                                      \
        } while (0)
        switch ((unsigned)operator) {
        case SXML_ARITHMETIC_OPERATOR_ADD: SXML_RUN_PROVEN_BATCH(+);
        case SXML_ARITHMETIC_OPERATOR_SUBTRACT: SXML_RUN_PROVEN_BATCH(-);
        case SXML_ARITHMETIC_OPERATOR_MULTIPLY: SXML_RUN_PROVEN_BATCH(*);
        case SXML_ARITHMETIC_OPERATOR_INTEGER_DIVIDE: SXML_RUN_PROVEN_BATCH(/);
        case SXML_ARITHMETIC_OPERATOR_MODULO: SXML_RUN_PROVEN_BATCH(%);
        default: return false;
        }
#undef SXML_RUN_PROVEN_BATCH
    }
/* Add and subtract in unsigned bits. The sign bit of the accumulated
   mask reports any signed overflow. int64_t has the same width and a
   two's-complement representation, so copying the bits is portable.
   The whole private batch falls back if any lane overflowed. */
#define SXML_RUN_SUM_BATCH(operation, overflow_bits)                   \
    do {                                                               \
        uint64_t overflow = 0;                                         \
        for (size_t index = 0; index < count; ++index) {                 \
            const uint64_t left_bits = (uint64_t)left[index];           \
            const uint64_t right_bits = (uint64_t)right[index];         \
            const uint64_t result = left_bits operation right_bits;    \
            overflow |= (overflow_bits);                              \
            memcpy(output + index, &result, sizeof(result));           \
        }                                                              \
        return (overflow >> 63) == 0;                                  \
    } while (0)
/* Dispatch once per instruction, then work on a contiguous column of values. */
#define SXML_RUN_ARITHMETIC_BATCH(operation)                          \
    for (size_t index = 0; index < count; ++index) {                 \
        if (!operation(left[index], right[index], &output[index])) { \
            return false;                                            \
        }                                                            \
    }                                                                \
    return true
    switch ((unsigned)operator) {
    case SXML_ARITHMETIC_OPERATOR_ADD:
        SXML_RUN_SUM_BATCH(+, (left_bits ^ result) & (right_bits ^ result));
    case SXML_ARITHMETIC_OPERATOR_SUBTRACT:
        SXML_RUN_SUM_BATCH(-, (left_bits ^ right_bits) & (left_bits ^ result));
    case SXML_ARITHMETIC_OPERATOR_MULTIPLY: SXML_RUN_ARITHMETIC_BATCH(sxml_integer_multiply_fits);
    case SXML_ARITHMETIC_OPERATOR_INTEGER_DIVIDE: SXML_RUN_ARITHMETIC_BATCH(sxml_integer_divide_fits);
    case SXML_ARITHMETIC_OPERATOR_MODULO: SXML_RUN_ARITHMETIC_BATCH(sxml_integer_modulo_fits);
    default: return false;
    }
#undef SXML_RUN_ARITHMETIC_BATCH
#undef SXML_RUN_SUM_BATCH
}

static void run_comparison_batch(sxml_ir_binary_operator operator, size_t count,
                                  const int64_t *left, const int64_t *right, int64_t *output) {
#define SXML_RUN_COMPARISON_BATCH(compare)                          \
    for (size_t index = 0; index < count; ++index) {                \
        output[index] = left[index] compare right[index];          \
    }                                                              \
    return
    switch ((unsigned)operator) {
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL: SXML_RUN_COMPARISON_BATCH(==);
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL: SXML_RUN_COMPARISON_BATCH(!=);
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS: SXML_RUN_COMPARISON_BATCH(<);
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL: SXML_RUN_COMPARISON_BATCH(<=);
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER: SXML_RUN_COMPARISON_BATCH(>);
    default: SXML_RUN_COMPARISON_BATCH(>=);
    }
#undef SXML_RUN_COMPARISON_BATCH
}

static void load_input_column(scalar_batch_input input, size_t start, size_t length, int64_t *values) {
    if (input.items != NULL) {
        for (size_t lane = 0; lane < length; ++lane) {
            values[lane] = input.items[start + lane].payload.integer;
        }
    } else if (input.packed_integers != NULL) {
        memcpy(values, input.packed_integers + start, length * sizeof(*values));
    } else if (input.modulus == 0 && input.step == -1) {
        const int64_t first = input.first - (int64_t)start;
        for (size_t lane = 0; lane < length; ++lane) {
            values[lane] = first - (int64_t)lane;
        }
    } else if (input.modulus == 0 && input.step == 1) {
        const int64_t first = input.first + (int64_t)start;
        for (size_t lane = 0; lane < length; ++lane) {
            values[lane] = first + (int64_t)lane;
        }
    } else {
        for (size_t lane = 0; lane < length; ++lane) {
            values[lane] = range_item(input, start + lane);
        }
    }
}

typedef struct scalar_batch_output {
    int64_t *projected;
    int64_t *sum;
    sxml_sequence_builder *selected;
    uint32_t *selected_nodes;
    size_t selection_count;
    sxml_status status;
    /* In quantifier mode, stop on this Boolean value. */
    bool stop_for;
    size_t stop_after;
} scalar_batch_output;

enum {
    SXML_INTEGER_ATTRIBUTE_CACHE_MINIMUM_ROWS = 1024,
    SXML_INTEGER_ATTRIBUTE_CACHE_MAXIMUM_ROWS = 1 << 23,
};

typedef struct scalar_integer_attribute_cache {
    sxml_name_identifier name;
    uint32_t first;
    uint32_t last;
    size_t count;
    size_t missing;
    bool has_values;
    /* Packed values, exact node numbers, then one validity bit per row.
       Row numbers are stored alongside the values so the block can be
       reused safely by any query over the same sequence. */
    int64_t values[];
} scalar_integer_attribute_cache;

static uint32_t *integer_cache_numbers(scalar_integer_attribute_cache *cache) {
    return (uint32_t *)(cache->values + cache->count);
}

/* Observe one scan before allocating a dense projection. Slots and row
   limits bound speculative memory independently of total tree size. */
static scalar_integer_attribute_cache *prepare_integer_attribute_cache(
    const sxml_stored_node_span *nodes, sxml_name_identifier name) {
    const size_t count = nodes->count;
    if (count < SXML_INTEGER_ATTRIBUTE_CACHE_MINIMUM_ROWS ||
        count > SXML_INTEGER_ATTRIBUTE_CACHE_MAXIMUM_ROWS || !nodes->is_document_ordered) {
        return NULL;
    }
    sxml_tree *tree = nodes->tree;
    const uint32_t first = nodes->numbers[0];
    const uint32_t last = nodes->numbers[count - 1];
    const sxml_tree_optimization_slot slots[] = {
        SXML_TREE_OPTIMIZATION_INTEGER_ATTRIBUTE_FIRST,
        SXML_TREE_OPTIMIZATION_INTEGER_ATTRIBUTE_SECOND,
    };
    for (size_t index = 0; index < sizeof(slots) / sizeof(*slots); ++index) {
        void **slot = &tree->optimizations[slots[index]];
        scalar_integer_attribute_cache *cache = *slot;
        if (cache != NULL && (cache->name.index != name.index || cache->first != first ||
                              cache->last != last || cache->count != count)) {
            continue;
        }
        if (cache != NULL && cache->has_values) {
            if (memcmp(integer_cache_numbers(cache), nodes->numbers, count * sizeof(uint32_t)) == 0) {
                return cache;
            }
            continue;
        }
        const bool has_values = cache != NULL;
        const size_t payload = has_values
            ? count * (sizeof(int64_t) + sizeof(uint32_t)) + (count + 7) / 8 : 0;
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
                (sxml_allocation_request){.byte_count = sizeof(*cache) + payload,
                    .alignment = alignof(scalar_integer_attribute_cache)}, &memory) != SXML_STATUS_OK) {
            return NULL;
        }
        sxml_allocator_release(tree->optimization_allocator, cache);
        cache = memory;
        *cache = (scalar_integer_attribute_cache){.name = name, .first = first, .last = last,
            .count = count, .missing = count, .has_values = has_values};
        *slot = cache;
        if (!has_values) {
            return NULL;
        }
        uint32_t *numbers = integer_cache_numbers(cache);
        memcpy(numbers, nodes->numbers, count * sizeof(*numbers));
        memset(numbers + count, 0, (count + 7) / 8);
        return cache;
    }
    return NULL;
}

typedef struct scalar_attribute_column {
    sxml_name_identifier name;
    uint32_t offset_hint;
    scalar_integer_attribute_cache *cache;
    bool is_prepared;
} scalar_attribute_column;

typedef struct scalar_attribute_block {
    sxml_tree *tree;
    const uint32_t *numbers;
    size_t start;
    size_t length;
    uint32_t active;
} scalar_attribute_block;

static inline bool read_attribute_lane(sxml_node_reference node,
                                        scalar_attribute_column *column, int64_t *value) {
    sxml_byte_view text;
    return sxml_arena_integer_attribute_text(node, column->name, &column->offset_hint, &text) &&
           sxml_lexical_read_inline_integer(text, value);
}

static bool load_attribute_column(const scalar_attribute_block *block, scalar_attribute_column *column,
                                   int64_t *output) {
    scalar_integer_attribute_cache *cache = column->cache;
    if (cache != NULL && cache->missing == 0) {
        memcpy(output, cache->values + block->start, block->length * sizeof(*output));
        return true;
    }
    if (cache == NULL) {
        for (size_t lane = 0; lane < block->length; ++lane) {
            const sxml_node_reference node = {.tree = block->tree,
                .node_index = {.index = block->numbers[lane]}};
            if ((block->active & (UINT32_C(1) << lane)) != 0 &&
                !read_attribute_lane(node, column, &output[lane])) {
                return false;
            }
        }
        return true;
    }
    uint8_t *valid = (uint8_t *)(integer_cache_numbers(cache) + cache->count);
    for (size_t lane = 0; lane < block->length; ++lane) {
        if ((block->active & (UINT32_C(1) << lane)) == 0) {
            continue;
        }
        const size_t position = block->start + lane;
        const uint8_t bit = (uint8_t)(1U << (position % 8));
        if ((valid[position / 8] & bit) == 0) {
            const sxml_node_reference node = {.tree = block->tree,
                .node_index = {.index = block->numbers[lane]}};
            if (!read_attribute_lane(node, column, &cache->values[position])) {
                return false;
            }
            valid[position / 8] |= bit;
            cache->missing -= 1;
        }
        output[lane] = cache->values[position];
    }
    return true;
}

static bool run_selected_lanes(sxml_scalar_instruction instruction, size_t length, uint32_t active,
                               int64_t *output, const int64_t *left, const int64_t *right) {
    for (size_t lane = 0; lane < length; ++lane) {
        if ((active & (UINT32_C(1) << lane)) == 0) {
            continue;
        }
        switch (instruction.opcode) {
        case SXML_SCALAR_ARITHMETIC:
            if (!sxml_operator_inline_integer_value((sxml_arithmetic_operator)instruction.operation,
                                                     left[lane], right[lane], &output[lane])) {
                return false;
            }
            break;
        case SXML_SCALAR_COMPARE:
            output[lane] = compare_values((sxml_ir_binary_operator)instruction.operation, left[lane], right[lane]);
            break;
        case SXML_SCALAR_COPY:
        case SXML_SCALAR_CHECK_INTEGER:
        case SXML_SCALAR_CHECK_BOOLEAN:
            output[lane] = left[lane];
            break;
        case SXML_SCALAR_BRANCH_FALSE:
        case SXML_SCALAR_JUMP:
        case SXML_SCALAR_CAST_ATTRIBUTE:
        case SXML_SCALAR_SUM_CHILDREN:
        case SXML_SCALAR_RESTART:
        case SXML_SCALAR_CALL:
        case SXML_SCALAR_RETURN:
            return false;
        }
    }
    return true;
}

static bool run_scalar_batches(const scalar_action *action, scalar_batch_input input,
                                size_t count, scalar_batch_output *results) {
    const sxml_scalar_plan *plan = action->plan;
    int64_t columns[SXML_SCALAR_MAX_SLOTS][SXML_SCALAR_BATCH_SIZE];
    scalar_attribute_column attributes[SXML_SCALAR_MAX_INSTRUCTIONS];
    if (input.nodes != NULL) {
        memset(attributes, 0, plan->instruction_count * sizeof(*attributes));
    }
    scalar_frame constants;
    initialize_registers(plan, &constants);
    sxml_scalar_range_request range;
    const uint64_t proven = count >= SXML_SCALAR_BATCH_SIZE * 4 && !plan->has_branches &&
        read_affine_input(action, input, count, &constants, &range)
        ? sxml_scalar_prove_inline_arithmetic(plan, &range) : 0;
    for (uint8_t index = 0; index < plan->constant_count; ++index) {
        const uint8_t slot = (uint8_t)(plan->first_constant + index);
        for (size_t lane = 0; lane < SXML_SCALAR_BATCH_SIZE; ++lane) {
            columns[slot][lane] = constants.values[slot];
        }
    }
    for (uint8_t index = 0; index < action->capture_count; ++index) {
        for (size_t lane = 0; lane < SXML_SCALAR_BATCH_SIZE; ++lane) {
            columns[action->capture_slots[index]][lane] = action->captures[index].value;
        }
    }
    for (size_t start = 0; start < count;) {
        const size_t length = count - start < SXML_SCALAR_BATCH_SIZE
            ? count - start : SXML_SCALAR_BATCH_SIZE;
        if (input.nodes == NULL) {
            load_input_column(input, start, length, columns[1]);
        }
        if (action->passes_position) {
            for (size_t lane = 0; lane < length; ++lane) {
                columns[2][lane] = (int64_t)(start + lane) + 1;
            }
        }
        const uint32_t all = UINT32_MAX >> (SXML_SCALAR_BATCH_SIZE - length);
        uint32_t reached[SXML_SCALAR_MAX_INSTRUCTIONS];
        if (plan->has_branches) {
            memset(reached, 0, plan->instruction_count * sizeof(*reached));
            reached[0] = all;
        }
        for (uint8_t pc = 0; pc < plan->instruction_count; ++pc) {
            const uint32_t active = plan->has_branches ? reached[pc] : all;
            if (active == 0) {
                continue;
            }
            const sxml_scalar_instruction instruction = plan->instructions[pc];
            int64_t *output = columns[instruction.output];
            const int64_t *left = columns[instruction.left];
            if (plan->has_branches) {
                if (instruction.opcode == SXML_SCALAR_BRANCH_FALSE) {
                    uint32_t taken = 0;
                    for (size_t lane = 0; lane < length; ++lane) {
                        const uint32_t marker = UINT32_C(1) << lane;
                        if ((active & marker) != 0 && left[lane] != 0) {
                            taken |= marker;
                        }
                    }
                    reached[pc + 1] |= taken;
                    reached[instruction.right] |= active ^ taken;
                    continue;
                }
                if (instruction.opcode == SXML_SCALAR_JUMP) {
                    reached[instruction.right] |= active;
                    continue;
                }
                if (pc + 1 < plan->instruction_count) {
                    reached[pc + 1] |= active;
                }
            }
            if (instruction.opcode == SXML_SCALAR_RETURN) {
                if (active != all) {
                    return false;
                }
                if (results->projected != NULL) {
                    memcpy(results->projected + start, output, length * sizeof(*output));
                } else if (results->sum != NULL) {
                    for (size_t lane = 0; lane < length; ++lane) {
                        if (!sxml_integer_add_fits(*results->sum, output[lane], results->sum)) {
                            return false;
                        }
                    }
                } else if (results->selected_nodes != NULL) {
                    for (size_t lane = 0; lane < length; ++lane) {
                        if (output[lane] != 0) {
                            results->selected_nodes[results->selection_count++] = input.nodes->numbers[start + lane];
                        }
                    }
                } else if (results->selected != NULL) {
                    for (size_t lane = 0; lane < length; ++lane) {
                        if (output[lane] != 0) {
                            results->status = sxml_sequence_builder_append_item(
                                results->selected, sxml_atomic_item_from_integer(columns[1][lane]));
                            if (results->status != SXML_STATUS_OK) {
                                return false;
                            }
                        }
                    }
                } else {
                    for (size_t lane = 0; lane < length; ++lane) {
                        if ((output[lane] != 0) == results->stop_for) {
                            results->stop_after = start + length;
                            return true;
                        }
                    }
                }
                break;
            }
            if (instruction.opcode == SXML_SCALAR_CAST_ATTRIBUTE) {
                scalar_attribute_column *column = &attributes[pc];
                if (!column->is_prepared) {
                    column->name = instruction.operand.name;
                    column->cache = prepare_integer_attribute_cache(input.nodes, column->name);
                    column->is_prepared = true;
                }
                if (!load_attribute_column(&(scalar_attribute_block){.tree = input.nodes->tree,
                        .numbers = input.nodes->numbers + start, .start = start,
                        .length = length, .active = active}, column, output)) {
                    return false;
                }
            } else if (active != all) {
                if (!run_selected_lanes(instruction, length, active, output, left, columns[instruction.right])) {
                    return false;
                }
            } else if (instruction.opcode == SXML_SCALAR_ARITHMETIC) {
                if (!run_arithmetic_batch((sxml_arithmetic_operator)instruction.operation,
                        &(scalar_arithmetic_columns){.count = length, .left = left,
                            .right = columns[instruction.right], .output = output,
                            .has_proved_range = (proven & (UINT64_C(1) << pc)) != 0})) {
                    return false;
                }
            } else if (instruction.opcode == SXML_SCALAR_COMPARE) {
                run_comparison_batch((sxml_ir_binary_operator)instruction.operation,
                                     length, left, columns[instruction.right], output);
            } else if (output != left) {
                memcpy(output, left, length * sizeof(*output));
            }
        }
        start += length;
    }
    return true;
}

typedef struct scalar_loop_batch {
    scalar_action action;
    scalar_batch_input input;
    uint64_t count;
    uint64_t budget;
} scalar_loop_batch;

static bool fits_batch_budget(const scalar_loop_batch *loop) {
    const uint64_t per_item = 16 + (uint64_t)loop->action.plan->instruction_count * 8;
    return (uint64_t)(size_t)loop->count == loop->count && loop->count <= loop->budget / per_item;
}

static sxml_status make_integer_projection(sxml_item_heap *heap, const scalar_loop_batch *loop,
                                           sxml_scalar_projection *projection) {
    const scalar_action *action = &loop->action;
    const uint64_t operations = action->plan->instruction_count;
    scalar_frame constants;
    sxml_scalar_range_request request;
    sxml_integer_formula formula = {.numerator.count = loop->count};
    if (loop->budget >= operations &&
        read_affine_input(action, loop->input, loop->count, &constants, &request) &&
        sxml_scalar_project_range(action->plan, &request,
            &formula.numerator.first, &formula.numerator.step, &formula.modulus)) {
        const sxml_status status = sxml_sequence_make_integer_formula(heap, formula, &projection->value);
        if (status == SXML_STATUS_OK) {
            projection->steps = operations;
            return SXML_STATUS_OK;
        }
        if (status == SXML_STATUS_LIMIT_EXCEEDED) {
            return SXML_STATUS_OK;
        }
        if (status != SXML_STATUS_ARITHMETIC_OVERFLOW) {
            return status;
        }
    }
    if (!fits_batch_budget(loop)) {
        return SXML_STATUS_OK;
    }
    const size_t count = (size_t)loop->count;
    int64_t *integers;
    sxml_sequence packed;
    const sxml_status status = sxml_sequence_allocate_packed_integers(heap, count, &packed, &integers);
    if (status == SXML_STATUS_LIMIT_EXCEEDED || status == SXML_STATUS_ARITHMETIC_OVERFLOW) {
        /* The ordinary callback might report an earlier error. */
        return SXML_STATUS_OK;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    scalar_batch_output output = {.projected = integers};
    if (!run_scalar_batches(action, loop->input, count, &output)) {
        sxml_sequence_release(packed);
        return SXML_STATUS_OK;
    }
    *projection = (sxml_scalar_projection){.value = packed,
        .steps = count * operations};
    return SXML_STATUS_OK;
}

static sxml_status evaluate_map_batches(sxml_dynamic_context *context,
                                         const scalar_loop_batch *map,
                                         sxml_sequence *result, bool *handled) {
    sxml_scalar_projection projection = {0};
    sxml_status status = make_integer_projection(context->item_heap, map, &projection);
    if (status != SXML_STATUS_OK ||
        projection.value.content.representation == SXML_ITEM_REPRESENTATION_NONE) {
        return status;
    }
    status = sxml_dynamic_context_charge_steps(context, projection.steps);
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(projection.value);
        return status;
    }
    *handled = true;
    *result = projection.value;
    return SXML_STATUS_OK;
}

static bool evaluate_batch_sum(sxml_dynamic_context *context, const scalar_loop_batch *loop,
                               sxml_sequence *result) {
    int64_t sum = 0;
    scalar_batch_output output = {.sum = &sum};
    const uint64_t steps = loop->count * loop->action.plan->instruction_count;
    if (!fits_batch_budget(loop) ||
        !run_scalar_batches(&loop->action, loop->input, (size_t)loop->count, &output) ||
        sxml_dynamic_context_charge_steps(context, steps) != SXML_STATUS_OK) {
        return false;
    }
    *result = sxml_sequence_from_item(sxml_atomic_item_from_integer(sum));
    return true;
}

static bool evaluate_polynomial_sum(sxml_dynamic_context *context, const scalar_loop_batch *loop,
                                    sxml_sequence *result) {
    const sxml_scalar_plan *plan = loop->action.plan;
    const uint64_t work = (uint64_t)plan->instruction_count * 8 + 16;
    sxml_scalar_range_request range;
    scalar_frame constants;
    int64_t sum;
    if (loop->budget < work || !read_affine_input(&loop->action, loop->input, loop->count, &constants, &range) ||
        !sxml_scalar_sum_polynomial(plan, &range, &sum) ||
        sxml_dynamic_context_charge_steps(context, work) != SXML_STATUS_OK) {
        return false;
    }
    *result = sxml_sequence_from_item(sxml_atomic_item_from_integer(sum));
    return true;
}

sxml_status sxml_try_scalar_integer_projection(
    sxml_dynamic_context *context, sxml_sequence input, sxml_sequence action,
    sxml_scalar_projection *projection) {
    *projection = (sxml_scalar_projection){0};
    uint64_t budget;
    uint64_t count;
    scalar_batch_input batch;
    if (context == NULL || !uses_default_frame_limits(context) ||
        !sxml_dynamic_context_plan_budget(context, &budget) ||
        !scalar_input_count(input, &count) || count < SXML_SCALAR_BATCH_SIZE ||
        count > INT64_MAX || !read_batch_input(input, &batch)) {
        return SXML_STATUS_OK;
    }
    if (action.content.representation == SXML_ITEM_REPRESENTATION_NONE) {
        sxml_sequence_retain(input);
        projection->value = input;
        return SXML_STATUS_OK;
    }
    scalar_action callback;
    if (!find_scalar_action(context, action.content, true, &callback)) {
        return SXML_STATUS_OK;
    }
    const sxml_scalar_plan *plan = callback.plan;
    if (plan->scans_tree || plan->maximum_inline_depth != 0 ||
        !is_batch_program(&callback, false)) {
        return SXML_STATUS_OK;
    }
    const scalar_loop_batch mapped = {.action = callback, .input = batch, .count = count, .budget = budget};
    return make_integer_projection(context->item_heap, &mapped, projection);
}

static sxml_status map_scalar_items(sxml_dynamic_context *context, const scalar_action *action,
                                    sxml_sequence input, uint64_t count,
                                    sxml_sequence_builder *builder, bool *completed) {
    const sxml_ir_function *function = action->function;
    scalar_frame frame;
    initialize_action(action, &frame);
    const uint32_t invariant_booleans = frame.booleans;
    scalar_stack stack = {.frames = &frame, .capacity = 1, .depth = 1};
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(input);
    for (uint64_t index = 0; index < count; ++index) {
        scalar_value input_value;
        sxml_iteration_step item;
        if (sxml_sequence_iterator_next(&iterator, NULL, &item) != SXML_STATUS_OK ||
            !item.has_item || !read_value(item.item, &input_value)) {
            return SXML_STATUS_OK;
        }
        frame.pc = 0;
        frame.booleans = invariant_booleans;
        set_value(&frame, 1, input_value.value, input_value.is_boolean);
        if (function->parameter_count == 2) {
            set_value(&frame, 2, (int64_t)(index + 1), false);
        }
        stack.depth = 1;
        uint64_t visited = 1;
        scalar_value value;
        if (!run(context, function, &stack, &frame, 1, &visited, &value)) {
            return SXML_STATUS_OK;
        }
        const sxml_status status = sxml_sequence_builder_append_item(builder, box_value(value).content);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    *completed = true;
    return SXML_STATUS_OK;
}

sxml_status sxml_evaluate_scalar_for_each(const sxml_function_call *call, bool *handled,
                                          sxml_sequence *result) {
    *handled = false;
    sxml_dynamic_context *context = call->dynamic_context;
    uint64_t budget;
    if (context == NULL || !uses_default_frame_limits(context) ||
        !sxml_dynamic_context_plan_budget(context, &budget)) {
        return SXML_STATUS_OK;
    }
    const sxml_sequence *arguments = call->arguments.sequences;
    const sxml_sequence input = arguments[0];
    uint64_t count;
    if (!scalar_input_count(input, &count)) {
        return SXML_STATUS_OK;
    }
    scalar_action action;
    if (!find_scalar_action(context, arguments[1].content, true, &action)) {
        return SXML_STATUS_OK;
    }
    const sxml_scalar_plan *plan = action.plan;
    if (plan->scans_tree || plan->maximum_inline_depth != 0) {
        return SXML_STATUS_OK;
    }
    scalar_batch_input batch;
    if (count >= SXML_SCALAR_BATCH_SIZE && count <= INT64_MAX &&
        is_batch_program(&action, false) && read_batch_input(input, &batch)) {
        const scalar_loop_batch mapped = {.action = action, .input = batch, .count = count, .budget = budget};
        return evaluate_map_batches(context, &mapped, result, handled);
    }
    if (count > budget / (16 + (uint64_t)plan->instruction_count * 8)) {
        return SXML_STATUS_OK;
    }
    sxml_sequence_builder *builder = NULL;
    sxml_status status = sxml_sequence_builder_create(context->allocator,
        &(sxml_sequence_builder_configuration){.item_heap = call->item_heap}, &builder);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    bool completed = false;
    status = map_scalar_items(context, &action, input, count, builder, &completed);
    if (status == SXML_STATUS_OK && completed) {
        status = sxml_sequence_builder_finish(builder, result);
    }
    sxml_sequence_builder_destroy(builder);
    if (status != SXML_STATUS_OK || !completed) {
        return status;
    }
    status = sxml_dynamic_context_charge_steps(context, count * plan->instruction_count);
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(*result);
    }
    *handled = status == SXML_STATUS_OK;
    return status;
}

static bool prepare_batch_predicate(const sxml_function_call *call,
                                     scalar_loop_batch *predicate) {
    sxml_dynamic_context *context = call->dynamic_context;
    uint64_t budget;
    uint64_t count;
    const sxml_sequence *arguments = call->arguments.sequences;
    if (call->arguments.sequence_count < 2 ||
        context == NULL || !uses_default_frame_limits(context) ||
        !sxml_dynamic_context_plan_budget(context, &budget) ||
        !scalar_input_count(arguments[0], &count) || count < SXML_SCALAR_BATCH_SIZE ||
        count > INT64_MAX ||
        !find_scalar_action(context, arguments[1].content, true, &predicate->action)) {
        return false;
    }
    const sxml_scalar_plan *plan = predicate->action.plan;
    if (plan->scans_tree || plan->maximum_inline_depth != 0 ||
        !is_batch_program(&predicate->action, true) ||
        !read_batch_input(arguments[0], &predicate->input)) {
        return false;
    }
    predicate->count = count;
    predicate->budget = budget;
    return true;
}

static bool select_integer_range(const scalar_loop_batch *predicate,
                                  sxml_scalar_range_selection *selection) {
    if (predicate->budget < UINT64_C(128) + predicate->action.plan->instruction_count) {
        return false;
    }
    const scalar_action *action = &predicate->action;
    scalar_frame constants;
    sxml_scalar_range_request request;
    return read_affine_input(action, predicate->input, predicate->count, &constants, &request) &&
           sxml_scalar_select_range(action->plan, &request, selection);
}

sxml_status sxml_evaluate_scalar_positions(sxml_dynamic_context *context,
    const sxml_scalar_position_request *request, sxml_scalar_position_outcome *outcome) {
    *outcome = (sxml_scalar_position_outcome){0};
    uint64_t budget;
    const sxml_ir_focus focus = request->focus;
    if (focus.context_value.value != 0 || focus.context_position.value == 0 || focus.context_size.value == 0 ||
        request->size < 128 || request->size > INT64_MAX ||
        !uses_default_frame_limits(context) || !sxml_dynamic_context_plan_budget(context, &budget)) {
        return SXML_STATUS_OK;
    }
    sxml_scalar_plan *plan = NULL;
    sxml_scalar_loop_captures captures;
    sxml_status status = sxml_compile_scalar_loop(context->allocator, request->owner,
        &(sxml_scalar_loop_request){.operation = SXML_SCALAR_LOOP_FILTER,
            .focus.context_value = focus.context_position, .body = request->predicate}, &captures, &plan);
    if (status != SXML_STATUS_OK || plan == NULL) {
        return status;
    }
    scalar_loop_batch positions = {
        .action = {.function = request->owner, .plan = plan, .capture_count = captures.count},
        .input = {.first = 1, .step = 1}, .count = request->size, .budget = budget};
    bool eligible = context->maximum_evaluation_depth - context->evaluation_depth > plan->maximum_inline_depth;
    for (uint8_t i = 0; eligible && i < captures.count; ++i) {
        const sxml_ir_atom source = captures.bindings[i].source;
        positions.action.capture_slots[i] = captures.bindings[i].register_index;
        if (source.atom_kind == SXML_IR_ATOM_KIND_SLOT && source.slot.value == focus.context_size.value) {
            positions.action.captures[i] = (scalar_value){.value = (int64_t)request->size};
        } else {
            sxml_sequence value;
            eligible = request->read_capture(context, source, &value) &&
                       read_value(value.content, &positions.action.captures[i]);
        }
    }
    if (eligible && is_batch_program(&positions.action, true) &&
        select_integer_range(&positions, &outcome->ranges)) {
        outcome->handled = true;
        for (size_t i = 0; i < outcome->ranges.count; ++i) {
            if (outcome->ranges.spans[i].stride != 1) {
                outcome->handled = false;
                break;
            }
        }
        if (outcome->handled) {
            status = sxml_dynamic_context_charge_steps(context, plan->instruction_count);
        }
    }
    sxml_allocator_release(context->allocator, plan);
    return status;
}

static sxml_status make_selected_range(sxml_item_heap *heap, scalar_batch_input input,
                                       sxml_scalar_range_span span, sxml_sequence *result) {
    sxml_integer_formula selected = {.numerator = {
        .first = range_numerator_at(input, span.start), .step = input.step, .count = span.count},
        .modulus = input.modulus};
    if (span.stride != 1 && span.count > 1) {
        const uint64_t next = span.start + span.stride;
        if (!sxml_integer_subtract_fits(range_numerator_at(input, next), selected.numerator.first,
                                        &selected.numerator.step)) {
            /* Such a gap fits only once in the signed 64-bit domain. */
            const sxml_sequence pair[] = {
                sxml_sequence_from_item(sxml_atomic_item_from_integer(range_item(input, span.start))),
                sxml_sequence_from_item(sxml_atomic_item_from_integer(range_item(input, next)))};
            return sxml_sequence_concatenate(heap,
                (sxml_sequence_view){.sequences = pair, .sequence_count = 2}, result);
        }
    }
    return sxml_sequence_make_integer_formula(heap, selected, result);
}

static sxml_status finish_range_filter(sxml_dynamic_context *context, scalar_batch_input input,
                                     const sxml_scalar_range_selection *selected, sxml_sequence *result) {
    if (selected->count == 0) {
        *result = sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    if (selected->count == 1) {
        return make_selected_range(context->item_heap, input, selected->spans[0], result);
    }
    sxml_sequence parts[2] = {0};
    sxml_status status = make_selected_range(context->item_heap, input, selected->spans[0], &parts[0]);
    if (status == SXML_STATUS_OK) {
        status = make_selected_range(context->item_heap, input, selected->spans[1], &parts[1]);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_concatenate(context->item_heap,
            (sxml_sequence_view){.sequences = parts, .sequence_count = 2}, result);
    }
    sxml_sequence_release(parts[0]);
    sxml_sequence_release(parts[1]);
    return status;
}

/* Bounds two binary searches, or one search and a small Euclidean solve. */
static sxml_status charge_range_selection(sxml_dynamic_context *context, const scalar_action *action) {
    return sxml_dynamic_context_charge_steps(context, 128 + action->plan->instruction_count);
}

static sxml_status evaluate_filter_batches(sxml_dynamic_context *context,
                                            const scalar_loop_batch *predicate,
                                            bool *handled, sxml_sequence *result) {
    sxml_scalar_range_selection selection;
    if (select_integer_range(predicate, &selection)) {
        sxml_status status = charge_range_selection(context, &predicate->action);
        if (status == SXML_STATUS_OK) {
            status = finish_range_filter(context, predicate->input, &selection, result);
        }
        *handled = status == SXML_STATUS_OK;
        return status;
    }
    if (!fits_batch_budget(predicate)) {
        return SXML_STATUS_OK;
    }
    sxml_sequence_builder *builder = NULL;
    void *selected_numbers = NULL;
    const sxml_stored_node_span *nodes = predicate->input.nodes;
    sxml_status status = nodes != NULL
        ? sxml_allocator_allocate_array(context->allocator,
            (sxml_array_allocation_request){.element_count = nodes->count, .element_size = sizeof(uint32_t),
                                            .element_alignment = alignof(uint32_t)}, &selected_numbers)
        : sxml_sequence_builder_create(context->allocator,
            &(sxml_sequence_builder_configuration){.item_heap = context->item_heap}, &builder);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    scalar_batch_output output = {.selected = builder, .selected_nodes = selected_numbers};
    const bool completed =
        run_scalar_batches(&predicate->action, predicate->input, (size_t)predicate->count, &output);
    if (completed && nodes != NULL) {
        sxml_stored_node_span selected = *nodes;
        selected.numbers = selected_numbers;
        selected.count = output.selection_count;
        status = sxml_sequence_make_stored_node_vector(context->item_heap, selected, result);
    } else {
        status = completed ? sxml_sequence_builder_finish(builder, result) : output.status;
    }
    if (selected_numbers != NULL) {
        sxml_allocator_release(context->allocator, selected_numbers);
    }
    sxml_sequence_builder_destroy(builder);
    if (status == SXML_STATUS_OK && completed) {
        const uint64_t operations = predicate->action.plan->instruction_count;
        status = sxml_dynamic_context_charge_steps(context, predicate->count * operations);
        if (status != SXML_STATUS_OK) {
            sxml_sequence_release(*result);
        }
        *handled = status == SXML_STATUS_OK;
    }
    return status;
}

sxml_status sxml_evaluate_scalar_filter(const sxml_function_call *call, bool *handled,
                                        sxml_sequence *result) {
    *handled = false;
    scalar_loop_batch predicate;
    return prepare_batch_predicate(call, &predicate)
        ? evaluate_filter_batches(call->dynamic_context, &predicate, handled, result) : SXML_STATUS_OK;
}

static sxml_status evaluate_quantifier_batches(sxml_dynamic_context *context,
                                                const scalar_loop_batch *predicate, bool every,
                                                bool *handled, sxml_sequence *result) {
    sxml_scalar_range_selection selection;
    if (select_integer_range(predicate, &selection)) {
        uint64_t selected = 0;
        for (size_t i = 0; i < selection.count; ++i) {
            selected += selection.spans[i].count;
        }
        const sxml_status status = charge_range_selection(context, &predicate->action);
        if (status == SXML_STATUS_OK) {
            const bool truth = every ? selected == predicate->count : selected != 0;
            *result = sxml_sequence_from_item(truth ? sxml_atomic_item_true() : sxml_atomic_item_false());
            *handled = true;
        }
        return status;
    }
    if (!fits_batch_budget(predicate)) {
        return SXML_STATUS_OK;
    }
    scalar_batch_output output = {.stop_for = !every};
    /* Overflow or a failed division in any lane replays the ordinary
       order, where an earlier item may already decide the answer. */
    if (!run_scalar_batches(&predicate->action, predicate->input, (size_t)predicate->count, &output)) {
        return SXML_STATUS_OK;
    }
    const uint64_t read_count = output.stop_after == 0 ? predicate->count : output.stop_after;
    const uint64_t operations = predicate->action.plan->instruction_count;
    const sxml_status status = sxml_dynamic_context_charge_steps(context, read_count * operations);
    if (status == SXML_STATUS_OK) {
        const bool truth = output.stop_after == 0 ? every : !every;
        *result = sxml_sequence_from_item(truth ? sxml_atomic_item_true() : sxml_atomic_item_false());
        *handled = true;
    }
    return status;
}

sxml_status sxml_evaluate_scalar_quantifier(const sxml_function_call *call, bool every,
                                            bool *handled, sxml_sequence *result) {
    *handled = false;
    scalar_loop_batch predicate;
    return prepare_batch_predicate(call, &predicate)
        ? evaluate_quantifier_batches(call->dynamic_context, &predicate, every, handled, result)
        : SXML_STATUS_OK;
}

typedef struct scalar_loop_key {
    const sxml_ir_function *owner;
    sxml_ir_expression_index body;
    sxml_ir_focus focus;
    bool maps_nodes;
    bool maps_elements;
    bool maps_doubles;
} scalar_loop_key;

typedef struct scalar_loop_cache_entry {
    scalar_loop_key key;
    sxml_scalar_plan *plan;
    sxml_scalar_loop_captures captures;
} scalar_loop_cache_entry;

enum { SXML_SCALAR_LOOP_CACHE_CAPACITY = 16 };

struct sxml_scalar_loop_cache {
    scalar_loop_cache_entry entries[SXML_SCALAR_LOOP_CACHE_CAPACITY];
};

void sxml_scalar_loop_cache_release(sxml_dynamic_context *context) {
    struct sxml_scalar_loop_cache *cache = context->scalar_loop_cache;
    if (cache == NULL) {
        return;
    }
    for (size_t index = 0; index < SXML_SCALAR_LOOP_CACHE_CAPACITY; ++index) {
        sxml_allocator_release(context->allocator, cache->entries[index].plan);
    }
    sxml_allocator_release(context->allocator, cache);
    context->scalar_loop_cache = NULL;
}

/* The outer evaluation retains its IR unit for this cache's lifetime. */
static scalar_loop_cache_entry *loop_cache_entry(sxml_dynamic_context *context, scalar_loop_key key) {
    if (context->unit != key.owner->unit) {
        return NULL;
    }
    if (context->scalar_loop_cache == NULL) {
        void *memory = NULL;
        if (sxml_allocator_allocate(context->allocator,
                (sxml_allocation_request){.byte_count = sizeof(struct sxml_scalar_loop_cache),
                                          .alignment = alignof(struct sxml_scalar_loop_cache)},
                &memory) != SXML_STATUS_OK) {
            return NULL;
        }
        context->scalar_loop_cache = memory;
        *context->scalar_loop_cache = (struct sxml_scalar_loop_cache){0};
    }
    const uint32_t index = (key.body.value * 5U + (key.maps_nodes ? 7U : 0U) +
                            (key.maps_elements ? 3U : 0U) + (key.maps_doubles ? 11U : 0U)) &
                           (SXML_SCALAR_LOOP_CACHE_CAPACITY - 1);
    return &context->scalar_loop_cache->entries[index];
}

static bool same_loop(scalar_loop_key first, scalar_loop_key second) {
    return first.owner == second.owner && first.body.value == second.body.value &&
        first.focus.context_value.value == second.focus.context_value.value &&
        first.focus.context_position.value == second.focus.context_position.value &&
        first.focus.context_size.value == second.focus.context_size.value &&
        first.maps_nodes == second.maps_nodes && first.maps_elements == second.maps_elements &&
        first.maps_doubles == second.maps_doubles;
}

typedef struct scalar_loop_preparation {
    scalar_loop_key key;
    const sxml_scalar_loop_request *loop;
} scalar_loop_preparation;

static sxml_status prepare_scalar_loop(sxml_dynamic_context *context, scalar_loop_preparation request,
                                       scalar_loop_cache_entry *entry) {
    if (same_loop(entry->key, request.key)) {
        return SXML_STATUS_OK;
    }
    scalar_loop_cache_entry compiled = {.key = request.key};
    sxml_scalar_loop_request loop = *request.loop;
    loop.maps_doubles = request.key.maps_doubles;
    const sxml_status status = sxml_compile_scalar_loop(context->allocator, request.key.owner, &loop,
                                                       &compiled.captures, &compiled.plan);
    if (status == SXML_STATUS_OK) {
        sxml_allocator_release(context->allocator, entry->plan);
        *entry = compiled;
    }
    return status;
}

typedef struct scalar_double_window {
    const double *input;
    double *output;
    size_t count;
} scalar_double_window;

static bool run_double_block(const sxml_scalar_plan *plan, scalar_double_window window,
                             double columns[SXML_SCALAR_MAX_SLOTS][SXML_SCALAR_BATCH_SIZE]) {
    const size_t byte_count = window.count * sizeof(double);
    memcpy(columns[1], window.input, byte_count);
    for (uint8_t pc = 0; pc < plan->instruction_count; ++pc) {
        const sxml_scalar_instruction instruction = plan->instructions[pc];
        double *output = columns[instruction.output];
        const double *left = columns[instruction.left];
        const double *right = columns[instruction.right];
        switch ((unsigned)instruction.opcode) {
        case SXML_SCALAR_RETURN:
            memcpy(window.output, output, byte_count);
            return true;
        case SXML_SCALAR_COPY:
            if (output != left) {
                memcpy(output, left, byte_count);
            }
            break;
        case SXML_SCALAR_ARITHMETIC:
#define SXML_RUN_DOUBLE_BATCH(operation)                                      \
            for (size_t index = 0; index < window.count; ++index) {           \
                output[index] = left[index] operation right[index];          \
            }                                                                 \
            break
            switch ((unsigned)instruction.operation) {
            case SXML_ARITHMETIC_OPERATOR_ADD: SXML_RUN_DOUBLE_BATCH(+);
            case SXML_ARITHMETIC_OPERATOR_SUBTRACT: SXML_RUN_DOUBLE_BATCH(-);
            case SXML_ARITHMETIC_OPERATOR_MULTIPLY: SXML_RUN_DOUBLE_BATCH(*);
            case SXML_ARITHMETIC_OPERATOR_DIVIDE: SXML_RUN_DOUBLE_BATCH(/);
            default: return false;
            }
#undef SXML_RUN_DOUBLE_BATCH
            break;
        default:
            return false;
        }
    }
    return false;
}

typedef struct scalar_double_loop_execution {
    const scalar_loop_cache_entry *entry;
    const double *input;
    sxml_scalar_capture_reader read_capture;
    size_t count;
    uint64_t budget;
} scalar_double_loop_execution;

/* The numeric values loaded as doubles carry their original types.
   A promotion is valid only at a binary operation with a double operand. */
static bool preserves_double_promotion(const sxml_scalar_plan *plan, uint32_t promoted) {
    for (uint8_t pc = 0; pc < plan->instruction_count; ++pc) {
        const sxml_scalar_instruction instruction = plan->instructions[pc];
        const uint32_t output = bit(instruction.output);
        const uint32_t left = bit(instruction.left);
        switch ((unsigned)instruction.opcode) {
        case SXML_SCALAR_COPY:
            promoted = (promoted & ~output) | ((promoted & left) != 0 ? output : 0);
            break;
        case SXML_SCALAR_ARITHMETIC:
            if ((promoted & left) != 0 && (promoted & bit(instruction.right)) != 0) {
                return false;
            }
            promoted &= ~output;
            break;
        case SXML_SCALAR_RETURN:
            return (promoted & output) == 0;
        default:
            return false;
        }
    }
    return false;
}

static sxml_status evaluate_double_loop(sxml_dynamic_context *context,
                                        const scalar_double_loop_execution *request,
                                        sxml_sequence *result) {
    const sxml_scalar_plan *plan = request->entry->plan;
    const uint64_t cost_per_item = 16 + (uint64_t)plan->instruction_count * 8;
    if (request->count > request->budget / cost_per_item) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    double columns[SXML_SCALAR_MAX_SLOTS][SXML_SCALAR_BATCH_SIZE];
    const uint8_t *constants = (const uint8_t *)(plan->instructions + plan->instruction_count);
    for (uint8_t index = 0; index < plan->constant_count; ++index) {
        double value;
        memcpy(&value, constants + (size_t)index * sizeof(value), sizeof(value));
        for (size_t lane = 0; lane < SXML_SCALAR_BATCH_SIZE; ++lane) {
            columns[plan->first_constant + index][lane] = value;
        }
    }
    uint32_t promoted = plan->promoted_constants;
    const sxml_scalar_loop_captures *captures = &request->entry->captures;
    for (uint8_t index = 0; index < captures->count; ++index) {
        const sxml_scalar_loop_capture *capture = &captures->bindings[index];
        sxml_sequence value;
        double number;
        if (!request->read_capture(context, capture->source, &value) ||
            !sxml_operator_read_promoted_double(context->item_heap, value.content, &number)) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        if (value.content.representation != SXML_ITEM_REPRESENTATION_DOUBLE) {
            promoted |= bit(capture->register_index);
        }
        for (size_t lane = 0; lane < SXML_SCALAR_BATCH_SIZE; ++lane) {
            columns[capture->register_index][lane] = number;
        }
    }
    if (promoted != 0 && !preserves_double_promotion(plan, promoted)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_packed_double_output output;
    sxml_status status = sxml_sequence_allocate_packed_doubles(context->item_heap, request->count, &output);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    for (size_t index = 0; index < request->count;) {
        const size_t remaining = request->count - index;
        const size_t length = remaining < SXML_SCALAR_BATCH_SIZE ? remaining : SXML_SCALAR_BATCH_SIZE;
        if (!run_double_block(plan, (scalar_double_window){.input = request->input + index,
                .output = output.values + index, .count = length}, columns)) {
            sxml_sequence_release(output.sequence);
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        index += length;
    }
    status = sxml_dynamic_context_charge_steps(context, cost_per_item * request->count);
    if (status == SXML_STATUS_OK) {
        *result = output.sequence;
    } else {
        sxml_sequence_release(output.sequence);
    }
    return status;
}

sxml_status sxml_evaluate_scalar_loop(sxml_dynamic_context *context, const sxml_ir_function *owner,
                                      const sxml_scalar_loop_request *loop, sxml_scalar_capture_reader read_capture,
                                      sxml_sequence *result, bool *handled) {
    *handled = false;
    uint64_t budget;
    uint64_t count;
    sxml_stored_node_span nodes;
    scalar_batch_input batch = {0};
    const double *doubles = NULL;
    if (!uses_default_frame_limits(context) || !sxml_dynamic_context_plan_budget(context, &budget) ||
        !scalar_input_count(loop->input, &count) || count < 128 ||
        count > INT64_MAX) {
        return SXML_STATUS_OK;
    }
    if (read_batch_nodes(context, loop->input, &nodes)) {
        batch.nodes = &nodes;
    } else if (!read_batch_input(loop->input, &batch)) {
        sxml_atomic_vector vector;
        if (loop->operation != SXML_SCALAR_LOOP_MAP ||
            !sxml_sequence_read_atomic_vector(loop->input, &vector) || vector.packed_doubles == NULL) {
            return SXML_STATUS_OK;
        }
        doubles = vector.packed_doubles;
    }
    /* The scan's working registers are fixed-size. A caller that requests
       unlimited evaluation can use the packed fast path past the generic
       speculation budget while still bounding work per invocation. */
    if ((batch.nodes != NULL || batch.packed_integers != NULL) &&
        context->maximum_evaluation_step_count == UINT64_MAX &&
        count <= SXML_INTEGER_ATTRIBUTE_CACHE_MAXIMUM_ROWS) {
        budget = UINT64_MAX - context->evaluation_step_count;
    }
    if (loop->operation == SXML_SCALAR_LOOP_SUM &&
        (batch.items != NULL || batch.packed_integers != NULL || batch.modulus != 0)) {
        return SXML_STATUS_OK;
    }
    const scalar_loop_key key = {.owner = owner, .body = loop->body, .focus = loop->focus,
                                 .maps_nodes = batch.nodes != NULL,
                                 .maps_elements = batch.nodes != NULL && nodes.common_kind == SXML_NODE_KIND_ELEMENT,
                                 .maps_doubles = doubles != NULL};
    scalar_loop_cache_entry temporary;
    scalar_loop_cache_entry *entry = loop_cache_entry(context, key);
    if (entry == NULL) {
        temporary = (scalar_loop_cache_entry){0};
        entry = &temporary;
    }
    sxml_status status = prepare_scalar_loop(context, (scalar_loop_preparation){.key = key, .loop = loop}, entry);
    if (status != SXML_STATUS_OK || entry->plan == NULL) {
        return status;
    }
    const sxml_scalar_plan *plan = entry->plan;
    const sxml_scalar_loop_captures *captures = &entry->captures;
    if (context->maximum_evaluation_depth - context->evaluation_depth <= plan->maximum_inline_depth) {
        if (entry == &temporary) {
            sxml_allocator_release(context->allocator, temporary.plan);
        }
        return SXML_STATUS_OK;
    }
    if (doubles != NULL) {
        status = evaluate_double_loop(context,
            &(scalar_double_loop_execution){.entry = entry, .input = doubles, .read_capture = read_capture,
                                            .count = (size_t)count, .budget = budget}, result);
        if (entry == &temporary) {
            sxml_allocator_release(context->allocator, temporary.plan);
        }
        *handled = status == SXML_STATUS_OK;
        return status == SXML_STATUS_INVALID_ARGUMENT ? SXML_STATUS_OK : status;
    }
    scalar_loop_batch batches = {
        .action = {.function = owner, .plan = plan,
                   .passes_position = loop->focus.context_position.value != 0, .capture_count = captures->count},
        .input = batch, .count = count, .budget = budget};
    for (uint8_t i = 0; i < captures->count; ++i) {
        sxml_sequence value;
        if (!read_capture(context, captures->bindings[i].source, &value) ||
            !read_value(value.content, &batches.action.captures[i])) {
            if (entry == &temporary) {
                sxml_allocator_release(context->allocator, temporary.plan);
            }
            return SXML_STATUS_OK;
        }
        batches.action.capture_slots[i] = captures->bindings[i].register_index;
    }
    const bool predicate = loop->operation != SXML_SCALAR_LOOP_MAP && loop->operation != SXML_SCALAR_LOOP_SUM;
    if (plan->scans_tree == (batch.nodes != NULL) && is_batch_program(&batches.action, predicate)) {
        switch (loop->operation) {
        case SXML_SCALAR_LOOP_SUM:
            *handled = batch.nodes != NULL ? evaluate_batch_sum(context, &batches, result)
                                           : evaluate_polynomial_sum(context, &batches, result);
            break;
        case SXML_SCALAR_LOOP_MAP:
            status = evaluate_map_batches(context, &batches, result, handled);
            break;
        case SXML_SCALAR_LOOP_FILTER:
            status = evaluate_filter_batches(context, &batches, handled, result);
            break;
        case SXML_SCALAR_LOOP_SOME:
        case SXML_SCALAR_LOOP_EVERY:
            status = evaluate_quantifier_batches(
                context, &batches, loop->operation == SXML_SCALAR_LOOP_EVERY, handled, result);
            break;
        }
    }
    if (entry == &temporary) {
        sxml_allocator_release(context->allocator, temporary.plan);
    }
    return status;
}

sxml_status sxml_evaluate_attribute_string_projection(
    sxml_dynamic_context *context, const sxml_ir_function *owner, const sxml_scalar_loop_request *loop,
    sxml_sequence *result, bool *handled) {
    *handled = false;
    uint64_t budget;
    sxml_stored_node_span nodes;
    sxml_name_identifier name;
    if (!uses_default_frame_limits(context) || !sxml_dynamic_context_plan_budget(context, &budget) ||
        !read_batch_nodes(context, loop->input, &nodes) ||
        nodes.count < 128 || nodes.count > budget / 24 ||
        !sxml_describe_attribute_string_projection(owner, loop, &name)) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate_array(context->allocator,
        (sxml_array_allocation_request){.element_count = nodes.count,
                                        .element_size = sizeof(sxml_item), .element_alignment = alignof(sxml_item)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item *items = memory;
    uint32_t hint = 0;
    size_t produced = 0;
    while (produced < nodes.count) {
        const sxml_node_reference row = {.tree = nodes.tree, .node_index = {.index = nodes.numbers[produced]}};
        sxml_byte_view text;
        if (!sxml_arena_flat_untyped_attribute(row, name, &hint, &text)) {
            break;
        }
        status = sxml_atomic_item_make(context->item_heap,
            &(sxml_atomic_item_request){.type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING, .datum_details.string.utf8 = text}},
            &items[produced]);
        if (status != SXML_STATUS_OK) {
            break;
        }
        produced += 1;
    }
    if (status == SXML_STATUS_OK && produced == nodes.count) {
        status = sxml_dynamic_context_charge_steps(context, (uint64_t)produced * 8);
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_make_vector_taking(context->item_heap,
                (sxml_item_view){.items = items, .item_count = produced}, result);
            *handled = status == SXML_STATUS_OK;
        }
    }
    if (!*handled) {
        for (size_t i = 0; i < produced; ++i) {
            sxml_item_release(items[i]);
        }
    }
    sxml_allocator_release(context->allocator, memory);
    return status;
}
