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
    const sxml_ir_function *caller;
    sxml_node_reference node;
    sxml_named_axis_cursor children;
    int64_t values[SXML_SCALAR_MAX_SLOTS];
    uint32_t booleans;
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

static scalar_value integer_value(int64_t value) {
    return (scalar_value){.value = value, .is_boolean = false};
}

static scalar_value boolean_value(int64_t value) {
    return (scalar_value){.value = value, .is_boolean = true};
}

/* The value in a register, with its type bit from booleans. */
static scalar_value register_value(const scalar_frame *frame, uint32_t booleans, uint8_t source) {
    return (scalar_value){.value = frame->values[source], .is_boolean = (booleans & bit(source)) != 0};
}

static void set_value(scalar_frame *frame, uint8_t destination, scalar_value value) {
    frame->values[destination] = value.value;
    frame->booleans = (frame->booleans & ~bit(destination)) |
                      (value.is_boolean ? bit(destination) : 0);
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
        set_value(frame, action->capture_slots[index], action->captures[index]);
    }
}

static bool read_attribute(sxml_node_reference node, sxml_name_identifier name, int64_t *value) {
    sxml_named_axis_cursor cursor;
    sxml_node_reference attribute;
    sxml_byte_view text;
    sxml_arena_named_axis_start(node, (sxml_named_axis_step){.axis = SXML_AXIS_ATTRIBUTE, .name = name}, &cursor);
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

/* One run of a scalar program: the frames it uses, how many visits it
   may start and has started, and the value it returned. */
typedef struct scalar_run {
    sxml_dynamic_context *context;
    scalar_stack stack;
    /* The caller's frames, where the stack starts; never released here. */
    scalar_frame *local;
    uint64_t visit_limit;
    uint64_t visited;
    scalar_value result;
} scalar_run;

static bool grow_stack(scalar_run *run) {
    scalar_stack *stack = &run->stack;
    const size_t capacity = stack->capacity * 2;
    void *memory = NULL;
    if (sxml_allocator_allocate(run->context->allocator,
            (sxml_allocation_request){.byte_count = capacity * sizeof(scalar_frame),
                                      .alignment = alignof(scalar_frame)}, &memory) != SXML_STATUS_OK) {
        return false;
    }
    memcpy(memory, stack->frames, stack->depth * sizeof(scalar_frame));
    if (stack->frames != run->local) {
        sxml_allocator_release(run->context->allocator, stack->frames);
    }
    stack->frames = memory;
    stack->capacity = capacity;
    return true;
}

/* Whether a plan calls linked scalar helpers. The dispatch loop is
   specialized for each, so the common plan runs without a second frame. */
typedef enum scalar_helpers {
    SXML_SCALAR_HELPERS_ABSENT,
    SXML_SCALAR_HELPERS_PRESENT,
} scalar_helpers;

#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
static inline bool run_program(scalar_run *run, const sxml_ir_function *function, scalar_helpers helpers) {
    const bool uses_helpers = helpers == SXML_SCALAR_HELPERS_PRESENT;
    sxml_dynamic_context *context = run->context;
    scalar_stack *stack = &run->stack;
    /* A local: the frames' int64_t stores may alias the run's fields. */
    const uint64_t visit_limit = run->visit_limit;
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
            set_value(frame, output, register_value(frame, booleans, left));
            break;
        case SXML_SCALAR_CHECK_INTEGER:
            if ((booleans & bit(left)) != 0) {
                return false;
            }
            set_value(frame, output, integer_value(frame->values[left]));
            break;
        case SXML_SCALAR_CHECK_BOOLEAN:
            if ((booleans & bit(left)) == 0) {
                return false;
            }
            set_value(frame, output, boolean_value(frame->values[left]));
            break;
        case SXML_SCALAR_CAST_ATTRIBUTE:
            if (!read_attribute(frame->node, instruction.operand.name, &value)) {
                return false;
            }
            set_value(frame, output, integer_value(value));
            break;
        case SXML_SCALAR_ARITHMETIC:
            if ((booleans & (bit(left) | bit(right))) != 0 ||
                !sxml_integer_operation_fits((sxml_arithmetic_operator)instruction.operation,
                    (sxml_integer_operands){.left_operand = frame->values[left],
                                            .right_operand = frame->values[right]}, &value)) {
                return false;
            }
            set_value(frame, output, integer_value(value));
            break;
        case SXML_SCALAR_COMPARE: {
            if (((booleans >> left) ^ (booleans >> right)) & 1U) {
                return false;
            }
            const bool matches = compare_values((sxml_ir_binary_operator)instruction.operation,
                                                frame->values[left], frame->values[right]);
            set_value(frame, output, boolean_value(matches));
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
                set_value(frame, output, integer_value(0));
                sxml_arena_named_axis_start(frame->node,
                    (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = instruction.operand.name},
                    &frame->children);
            }
            sxml_node_reference child;
            if (!sxml_arena_named_axis_next(&frame->children, &child)) {
                frame->folding = false;
                break;
            }
            if (stack->depth >= context->maximum_evaluation_depth - context->evaluation_depth -
                                    plan->maximum_inline_depth ||
                (stack->depth == stack->capacity && !grow_stack(run))) {
                return false;
            }
            frame = &stack->frames[stack->depth - 1];
            frame->pc -= 1;
            scalar_frame *next = &stack->frames[stack->depth++];
            next->node = child;
            initialize_registers(plan, next);
            const uint8_t inputs[] = {left, right, instruction.operation};
            for (uint32_t parameter = 2; parameter <= function->parameter_count; ++parameter) {
                set_value(next, (uint8_t)parameter, register_value(frame, booleans, inputs[parameter - 2]));
            }
            frame = next;
            run->visited += 1;
            break;
        }
        case SXML_SCALAR_RESTART: {
            if (run->visited >= visit_limit) {
                return false;
            }
            run->visited += 1;
            int64_t arguments[SXML_SCALAR_MAX_PARAMETERS];
            uint32_t argument_booleans = 0;
            for (uint32_t parameter = 0; parameter < function->parameter_count; ++parameter) {
                const uint8_t input = instruction.operand.arguments[parameter];
                arguments[parameter] = frame->values[input];
                argument_booleans |= ((booleans >> input) & 1U) << (parameter + 1);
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
            if (stack->depth == stack->capacity && !grow_stack(run)) {
                return false;
            }
            frame = &stack->frames[stack->depth - 1];
            scalar_frame *next = &stack->frames[stack->depth++];
            initialize_registers(callee->scalar_plan, next);
            next->caller = function;
            const uint8_t inputs[] = {left, right, instruction.operation};
            for (uint32_t parameter = 0; parameter < callee->parameter_count; ++parameter) {
                set_value(next, (uint8_t)(parameter + 1), register_value(frame, booleans, inputs[parameter]));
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
                set_value(frame, plan->instructions[frame->pc - 1].output,
                          (scalar_value){.value = value, .is_boolean = is_boolean});
                break;
            }
            if (--stack->depth == 0) {
                run->result = (scalar_value){value, is_boolean};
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

static bool run_scalar_program(scalar_run *run, const sxml_ir_function *function) {
    if (function->scalar_plan->helper_cost != 0) {
        return run_program(run, function, SXML_SCALAR_HELPERS_PRESENT);
    }
    return run_program(run, function, SXML_SCALAR_HELPERS_ABSENT);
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
    /* Only a plan that scans the tree reads the node. */
    local[0].node = (sxml_node_reference){0};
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
    const uint32_t first_scalar_slot = plan->scans_tree ? 2 : 1;
    for (uint32_t parameter = first_scalar_slot; parameter <= function->parameter_count; ++parameter) {
        scalar_value argument;
        if (!read_value(arguments[parameter - 1].content, &argument)) {
            return false;
        }
        set_value(local, (uint8_t)parameter, argument);
    }
    for (size_t capture_index = 0; capture_index < call->captures.sequence_count; ++capture_index) {
        scalar_value capture;
        if (!read_value(call->captures.sequences[capture_index].content, &capture)) {
            return false;
        }
        set_value(local, (uint8_t)(function->parameter_count + capture_index + 1), capture);
    }

    scalar_run run = {.context = context,
                      .stack = {.frames = local, .capacity = sizeof(local) / sizeof(*local), .depth = 1},
                      .local = local, .visit_limit = visit_limit, .visited = 1};
    const bool success = run_scalar_program(&run, function);
    if (run.stack.frames != local) {
        sxml_allocator_release(context->allocator, run.stack.frames);
    }
    if (!success || sxml_dynamic_context_charge_steps(
            context, run.visited * visit_cost) != SXML_STATUS_OK) {
        return false;
    }
    *result = box_value(run.result);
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

/* What a callback receives: the item and optionally its position, or an
   accumulator and the item. */
typedef enum scalar_callback_kind {
    SXML_SCALAR_CALLBACK_ITEM_AND_POSITION,
    SXML_SCALAR_CALLBACK_ACCUMULATOR,
} scalar_callback_kind;

/* A function item to run as a scalar callback of the given kind. */
typedef struct scalar_callback {
    sxml_item item;
    scalar_callback_kind kind;
} scalar_callback;

static bool find_scalar_action(sxml_dynamic_context *context, scalar_callback callback,
                               scalar_action *action) {
    const bool passes_position = callback.kind == SXML_SCALAR_CALLBACK_ITEM_AND_POSITION;
    sxml_item item = callback.item;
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
    if (!find_scalar_action(context,
            (scalar_callback){.item = arguments[2].content, .kind = SXML_SCALAR_CALLBACK_ACCUMULATOR}, &action)) {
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
    /* The plans run here never scan the tree, so never read the node. */
    frame.node = (sxml_node_reference){0};
    initialize_action(&action, &frame);
    const uint32_t invariant_booleans = frame.booleans;
    scalar_run run = {.context = context, .stack = {.frames = &frame, .capacity = 1, .depth = 1},
                      .local = &frame, .visit_limit = 1};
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
        set_value(&frame, 1, accumulator);
        set_value(&frame, 2, input_value);
        run.stack.depth = 1;
        run.visited = 1;
        if (!run_scalar_program(&run, function)) {
            return false;
        }
        accumulator = run.result;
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

/* A scalar action over count inputs, within a step budget. */
typedef struct scalar_loop_batch {
    scalar_action action;
    scalar_batch_input input;
    uint64_t count;
    uint64_t budget;
} scalar_loop_batch;

typedef struct batch_register_types {
    uint32_t integers;
    uint32_t booleans;
} batch_register_types;

/* The register types known on entry to each instruction, for those
   reached so far (one bit per instruction in reached). */
typedef struct batch_type_flow {
    batch_register_types incoming[SXML_SCALAR_MAX_INSTRUCTIONS];
    uint64_t reached;
} batch_type_flow;

static void merge_batch_types(batch_type_flow *flow, size_t instruction_index, batch_register_types types) {
    const uint64_t marker = UINT64_C(1) << instruction_index;
    if ((flow->reached & marker) == 0) {
        flow->incoming[instruction_index] = types;
        flow->reached |= marker;
    } else {
        flow->incoming[instruction_index].integers &= types.integers;
        flow->incoming[instruction_index].booleans &= types.booleans;
    }
}

/* The type a scalar program must return. */
typedef enum scalar_result_type {
    SXML_SCALAR_RESULT_INTEGER,
    SXML_SCALAR_RESULT_BOOLEAN,
} scalar_result_type;

/* Register types at a merge must hold on every route to the instruction.
   Only forward branches are admitted to this executor. */
static bool is_batch_program(const scalar_action *action, scalar_result_type result_type) {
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
    batch_type_flow flow;
    flow.reached = 1;
    if (plan->has_branches) {
        flow.incoming[0] = (batch_register_types){.integers = integers, .booleans = booleans};
    }
    for (uint8_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
        if (plan->has_branches) {
            if ((flow.reached & (UINT64_C(1) << instruction_index)) == 0) {
                continue;
            }
            integers = flow.incoming[instruction_index].integers;
            booleans = flow.incoming[instruction_index].booleans;
        }
        const sxml_scalar_instruction instruction = plan->instructions[instruction_index];
        if (instruction.opcode == SXML_SCALAR_BRANCH_FALSE || instruction.opcode == SXML_SCALAR_JUMP) {
            if (!plan->has_branches || instruction.right <= instruction_index ||
                instruction.right >= plan->instruction_count) {
                return false;
            }
            const batch_register_types types = {.integers = integers, .booleans = booleans};
            merge_batch_types(&flow, instruction.right, types);
            if (instruction.opcode == SXML_SCALAR_BRANCH_FALSE) {
                if (((integers | booleans) & bit(instruction.left)) == 0) {
                    return false;
                }
                merge_batch_types(&flow, (size_t)instruction_index + 1, types);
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
            return instruction_index + 1 == plan->instruction_count &&
                   ((result_type == SXML_SCALAR_RESULT_BOOLEAN ? booleans : integers) &
                    bit(instruction.output)) != 0;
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
        if (plan->has_branches && instruction_index + 1 < plan->instruction_count) {
            merge_batch_types(&flow, (size_t)instruction_index + 1,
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

/* Describes an affine loop's input range to the range analysis. The
   request borrows constants' registers. */
static bool read_affine_input(const scalar_loop_batch *loop, scalar_frame *constants,
                              sxml_scalar_range_request *request) {
    const scalar_action *action = &loop->action;
    const scalar_batch_input input = loop->input;
    const uint64_t count = loop->count;
    if (input.items != NULL || input.packed_integers != NULL || input.nodes != NULL) {
        return false;
    }
    initialize_action(action, constants);
    uint32_t fixed = 0;
    for (uint32_t register_index = action->plan->first_constant; register_index < SXML_SCALAR_MAX_SLOTS;
         ++register_index) {
        fixed |= UINT32_C(1) << register_index;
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

/* The operand and result columns of one instruction over count lanes.
   has_proved_range applies to arithmetic: the range analysis proved
   every lane's operation fits. */
typedef struct scalar_operand_columns {
    size_t count;
    const int64_t *left;
    const int64_t *right;
    int64_t *output;
    bool has_proved_range;
} scalar_operand_columns;

static bool run_arithmetic_batch(sxml_arithmetic_operator operator,
                                  const scalar_operand_columns *columns) {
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

static void run_comparison_batch(sxml_ir_binary_operator operator, const scalar_operand_columns *columns) {
    const size_t count = columns->count;
    const int64_t *left = columns->left;
    const int64_t *right = columns->right;
    int64_t *output = columns->output;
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

/* The inputs start to start + length of a batch, one per lane. */
typedef struct scalar_lane_window {
    size_t start;
    size_t length;
} scalar_lane_window;

static void load_input_column(scalar_batch_input input, scalar_lane_window window, int64_t *values) {
    const size_t start = window.start;
    const size_t length = window.length;
    if (input.items != NULL) {
        for (size_t lane_index = 0; lane_index < length; ++lane_index) {
            values[lane_index] = input.items[start + lane_index].payload.integer;
        }
    } else if (input.packed_integers != NULL) {
        memcpy(values, input.packed_integers + start, length * sizeof(*values));
    } else if (input.modulus == 0 && input.step == -1) {
        const int64_t first = input.first - (int64_t)start;
        for (size_t lane_index = 0; lane_index < length; ++lane_index) {
            values[lane_index] = first - (int64_t)lane_index;
        }
    } else if (input.modulus == 0 && input.step == 1) {
        const int64_t first = input.first + (int64_t)start;
        for (size_t lane_index = 0; lane_index < length; ++lane_index) {
            values[lane_index] = first + (int64_t)lane_index;
        }
    } else {
        for (size_t lane_index = 0; lane_index < length; ++lane_index) {
            values[lane_index] = range_item(input, start + lane_index);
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
    return sxml_arena_integer_attribute_text(node,
               (sxml_attribute_probe){.name = column->name, .offset_hint = &column->offset_hint}, &text) &&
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
        for (size_t lane_index = 0; lane_index < block->length; ++lane_index) {
            const sxml_node_reference node = {.tree = block->tree,
                .node_index = {.index = block->numbers[lane_index]}};
            if ((block->active & (UINT32_C(1) << lane_index)) != 0 &&
                !read_attribute_lane(node, column, &output[lane_index])) {
                return false;
            }
        }
        return true;
    }
    uint8_t *valid = (uint8_t *)(integer_cache_numbers(cache) + cache->count);
    for (size_t lane_index = 0; lane_index < block->length; ++lane_index) {
        if ((block->active & (UINT32_C(1) << lane_index)) == 0) {
            continue;
        }
        const size_t position = block->start + lane_index;
        const uint8_t bit = (uint8_t)(1U << (position % 8));
        if ((valid[position / 8] & bit) == 0) {
            const sxml_node_reference node = {.tree = block->tree,
                .node_index = {.index = block->numbers[lane_index]}};
            if (!read_attribute_lane(node, column, &cache->values[position])) {
                return false;
            }
            valid[position / 8] |= bit;
            cache->missing -= 1;
        }
        output[lane_index] = cache->values[position];
    }
    return true;
}

static bool run_selected_lanes(sxml_scalar_instruction instruction, const scalar_operand_columns *columns,
                               uint32_t active) {
    const int64_t *left = columns->left;
    const int64_t *right = columns->right;
    int64_t *output = columns->output;
    for (size_t lane_index = 0; lane_index < columns->count; ++lane_index) {
        if ((active & (UINT32_C(1) << lane_index)) == 0) {
            continue;
        }
        switch (instruction.opcode) {
        case SXML_SCALAR_ARITHMETIC:
            if (!sxml_operator_inline_integer_value((sxml_arithmetic_operator)instruction.operation,
                    (sxml_integer_operands){.left_operand = left[lane_index], .right_operand = right[lane_index]}, &output[lane_index])) {
                return false;
            }
            break;
        case SXML_SCALAR_COMPARE:
            output[lane_index] = compare_values((sxml_ir_binary_operator)instruction.operation,
                                                left[lane_index], right[lane_index]);
            break;
        case SXML_SCALAR_COPY:
        case SXML_SCALAR_CHECK_INTEGER:
        case SXML_SCALAR_CHECK_BOOLEAN:
            output[lane_index] = left[lane_index];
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

static bool run_scalar_batches(const scalar_loop_batch *loop, scalar_batch_output *results) {
    const scalar_action *action = &loop->action;
    const scalar_batch_input input = loop->input;
    const size_t count = (size_t)loop->count;
    const sxml_scalar_plan *plan = action->plan;
    /* Node numbers are selected from stored nodes; items, from the input
       values that column 1 holds when there are no nodes. */
    if ((results->selected_nodes != NULL && input.nodes == NULL) ||
        (results->selected != NULL && input.nodes != NULL)) {
        return false;
    }
    int64_t columns[SXML_SCALAR_MAX_SLOTS][SXML_SCALAR_BATCH_SIZE];
    scalar_attribute_column attributes[SXML_SCALAR_MAX_INSTRUCTIONS];
    if (input.nodes != NULL) {
        memset(attributes, 0, plan->instruction_count * sizeof(*attributes));
    }
    scalar_frame constants;
    initialize_registers(plan, &constants);
    sxml_scalar_range_request range;
    const uint64_t proven = count >= (size_t)SXML_SCALAR_BATCH_SIZE * 4 && !plan->has_branches &&
        read_affine_input(loop, &constants, &range)
        ? sxml_scalar_prove_inline_arithmetic(plan, &range) : 0;
    for (uint8_t index = 0; index < plan->constant_count; ++index) {
        const uint8_t slot = (uint8_t)(plan->first_constant + index);
        for (size_t lane_index = 0; lane_index < SXML_SCALAR_BATCH_SIZE; ++lane_index) {
            columns[slot][lane_index] = constants.values[slot];
        }
    }
    for (uint8_t index = 0; index < action->capture_count; ++index) {
        for (size_t lane_index = 0; lane_index < SXML_SCALAR_BATCH_SIZE; ++lane_index) {
            columns[action->capture_slots[index]][lane_index] = action->captures[index].value;
        }
    }
    for (size_t start = 0; start < count;) {
        const size_t length = count - start < SXML_SCALAR_BATCH_SIZE
            ? count - start : SXML_SCALAR_BATCH_SIZE;
        if (input.nodes == NULL) {
            load_input_column(input, (scalar_lane_window){.start = start, .length = length}, columns[1]);
        }
        if (action->passes_position) {
            for (size_t lane_index = 0; lane_index < length; ++lane_index) {
                columns[2][lane_index] = (int64_t)(start + lane_index) + 1;
            }
        }
        const uint32_t all = UINT32_MAX >> (SXML_SCALAR_BATCH_SIZE - length);
        uint32_t reached[SXML_SCALAR_MAX_INSTRUCTIONS];
        if (plan->has_branches) {
            memset(reached, 0, plan->instruction_count * sizeof(*reached));
            reached[0] = all;
        }
        for (uint8_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
            const uint32_t active = plan->has_branches ? reached[instruction_index] : all;
            if (active == 0) {
                continue;
            }
            const sxml_scalar_instruction instruction = plan->instructions[instruction_index];
            int64_t *output = columns[instruction.output];
            const int64_t *left = columns[instruction.left];
            if (plan->has_branches) {
                if (instruction.opcode == SXML_SCALAR_BRANCH_FALSE) {
                    uint32_t taken = 0;
                    for (size_t lane_index = 0; lane_index < length; ++lane_index) {
                        const uint32_t marker = UINT32_C(1) << lane_index;
                        if ((active & marker) != 0 && left[lane_index] != 0) {
                            taken |= marker;
                        }
                    }
                    reached[instruction_index + 1] |= taken;
                    reached[instruction.right] |= active ^ taken;
                    continue;
                }
                if (instruction.opcode == SXML_SCALAR_JUMP) {
                    reached[instruction.right] |= active;
                    continue;
                }
                if (instruction_index + 1 < plan->instruction_count) {
                    reached[instruction_index + 1] |= active;
                }
            }
            if (instruction.opcode == SXML_SCALAR_RETURN) {
                if (active != all) {
                    return false;
                }
                if (results->projected != NULL) {
                    memcpy(results->projected + start, output, length * sizeof(*output));
                } else if (results->sum != NULL) {
                    for (size_t lane_index = 0; lane_index < length; ++lane_index) {
                        if (!sxml_integer_add_fits(*results->sum, output[lane_index], results->sum)) {
                            return false;
                        }
                    }
                } else if (results->selected_nodes != NULL) {
                    for (size_t lane_index = 0; lane_index < length; ++lane_index) {
                        if (output[lane_index] != 0) {
                            results->selected_nodes[results->selection_count++] = input.nodes->numbers[start + lane_index];
                        }
                    }
                } else if (results->selected != NULL) {
                    for (size_t lane_index = 0; lane_index < length; ++lane_index) {
                        if (output[lane_index] != 0) {
                            results->status = sxml_sequence_builder_append_item(
                                results->selected, sxml_atomic_item_from_integer(columns[1][lane_index]));
                            if (results->status != SXML_STATUS_OK) {
                                return false;
                            }
                        }
                    }
                } else {
                    for (size_t lane_index = 0; lane_index < length; ++lane_index) {
                        if ((output[lane_index] != 0) == results->stop_for) {
                            results->stop_after = start + length;
                            return true;
                        }
                    }
                }
                break;
            }
            if (instruction.opcode == SXML_SCALAR_CAST_ATTRIBUTE) {
                /* Only a plan over stored nodes reads attributes. */
                if (input.nodes == NULL) {
                    return false;
                }
                scalar_attribute_column *column = &attributes[instruction_index];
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
                if (!run_selected_lanes(instruction,
                        &(scalar_operand_columns){.count = length, .left = left,
                            .right = columns[instruction.right], .output = output}, active)) {
                    return false;
                }
            } else if (instruction.opcode == SXML_SCALAR_ARITHMETIC) {
                if (!run_arithmetic_batch((sxml_arithmetic_operator)instruction.operation,
                        &(scalar_operand_columns){.count = length, .left = left,
                            .right = columns[instruction.right], .output = output,
                            .has_proved_range = (proven & (UINT64_C(1) << instruction_index)) != 0})) {
                    return false;
                }
            } else if (instruction.opcode == SXML_SCALAR_COMPARE) {
                run_comparison_batch((sxml_ir_binary_operator)instruction.operation,
                    &(scalar_operand_columns){.count = length, .left = left,
                                              .right = columns[instruction.right], .output = output});
            } else if (output != left) {
                memcpy(output, left, length * sizeof(*output));
            }
        }
        start += length;
    }
    return true;
}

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
    sxml_integer_formula formula;
    if (loop->budget >= operations &&
        read_affine_input(loop, &constants, &request) &&
        sxml_scalar_project_range(action->plan, &request, &formula)) {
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
    sxml_packed_integer_output allocated = {0};
    const sxml_status status = sxml_sequence_allocate_packed_integers(heap, count, &allocated);
    int64_t *integers = allocated.values;
    const sxml_sequence packed = allocated.sequence;
    if (status == SXML_STATUS_LIMIT_EXCEEDED || status == SXML_STATUS_ARITHMETIC_OVERFLOW) {
        /* The ordinary callback might report an earlier error. */
        return SXML_STATUS_OK;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    scalar_batch_output output = {.projected = integers};
    if (!run_scalar_batches(loop, &output)) {
        sxml_sequence_release(packed);
        return SXML_STATUS_OK;
    }
    *projection = (sxml_scalar_projection){.value = packed,
        .steps = count * operations};
    return SXML_STATUS_OK;
}

static sxml_status evaluate_map_batches(sxml_dynamic_context *context, const scalar_loop_batch *map,
                                         sxml_scalar_outcome *outcome) {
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
    outcome->handled = true;
    outcome->result = projection.value;
    return SXML_STATUS_OK;
}

static bool evaluate_batch_sum(sxml_dynamic_context *context, const scalar_loop_batch *loop,
                               sxml_sequence *result) {
    int64_t sum = 0;
    scalar_batch_output output = {.sum = &sum};
    const uint64_t steps = loop->count * loop->action.plan->instruction_count;
    if (!fits_batch_budget(loop) ||
        !run_scalar_batches(loop, &output) ||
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
    if (loop->budget < work || !read_affine_input(loop, &constants, &range) ||
        !sxml_scalar_sum_polynomial(plan, &range, &sum) ||
        sxml_dynamic_context_charge_steps(context, work) != SXML_STATUS_OK) {
        return false;
    }
    *result = sxml_sequence_from_item(sxml_atomic_item_from_integer(sum));
    return true;
}

sxml_status sxml_try_scalar_integer_projection(
    sxml_dynamic_context *context, const sxml_scalar_integer_mapping *mapping,
    sxml_scalar_projection *projection) {
    const sxml_sequence input = mapping->input;
    const sxml_sequence action = mapping->action;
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
    if (!find_scalar_action(context,
            (scalar_callback){.item = action.content, .kind = SXML_SCALAR_CALLBACK_ITEM_AND_POSITION},
            &callback)) {
        return SXML_STATUS_OK;
    }
    const sxml_scalar_plan *plan = callback.plan;
    if (plan->scans_tree || plan->maximum_inline_depth != 0 ||
        !is_batch_program(&callback, SXML_SCALAR_RESULT_INTEGER)) {
        return SXML_STATUS_OK;
    }
    const scalar_loop_batch mapped = {.action = callback, .input = batch, .count = count, .budget = budget};
    return make_integer_projection(context->item_heap, &mapped, projection);
}

/* Items to map one at a time into builder. is_complete is set when every
   item mapped; otherwise the caller falls back to the ordinary call. */
typedef struct scalar_item_mapping {
    const scalar_action *action;
    sxml_sequence input;
    uint64_t count;
    sxml_sequence_builder *builder;
    bool is_complete;
} scalar_item_mapping;

static sxml_status map_scalar_items(sxml_dynamic_context *context, scalar_item_mapping *mapping) {
    const scalar_action *action = mapping->action;
    const sxml_ir_function *function = action->function;
    scalar_frame frame;
    /* The plans run here never scan the tree, so never read the node. */
    frame.node = (sxml_node_reference){0};
    initialize_action(action, &frame);
    const uint32_t invariant_booleans = frame.booleans;
    scalar_run run = {.context = context, .stack = {.frames = &frame, .capacity = 1, .depth = 1},
                      .local = &frame, .visit_limit = 1};
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(mapping->input);
    for (uint64_t index = 0; index < mapping->count; ++index) {
        scalar_value input_value;
        sxml_iteration_step item;
        if (sxml_sequence_iterator_next(&iterator, NULL, &item) != SXML_STATUS_OK ||
            !item.has_item || !read_value(item.item, &input_value)) {
            return SXML_STATUS_OK;
        }
        frame.pc = 0;
        frame.booleans = invariant_booleans;
        set_value(&frame, 1, input_value);
        if (function->parameter_count == 2) {
            set_value(&frame, 2, integer_value((int64_t)(index + 1)));
        }
        run.stack.depth = 1;
        run.visited = 1;
        if (!run_scalar_program(&run, function)) {
            return SXML_STATUS_OK;
        }
        const sxml_status status = sxml_sequence_builder_append_item(mapping->builder,
                                                                     box_value(run.result).content);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    mapping->is_complete = true;
    return SXML_STATUS_OK;
}

sxml_status sxml_evaluate_scalar_for_each(const sxml_function_call *call, sxml_scalar_outcome *outcome) {
    outcome->handled = false;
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
    if (!find_scalar_action(context,
            (scalar_callback){.item = arguments[1].content, .kind = SXML_SCALAR_CALLBACK_ITEM_AND_POSITION},
            &action)) {
        return SXML_STATUS_OK;
    }
    const sxml_scalar_plan *plan = action.plan;
    if (plan->scans_tree || plan->maximum_inline_depth != 0) {
        return SXML_STATUS_OK;
    }
    scalar_batch_input batch;
    if (count >= SXML_SCALAR_BATCH_SIZE && count <= INT64_MAX &&
        is_batch_program(&action, SXML_SCALAR_RESULT_INTEGER) && read_batch_input(input, &batch)) {
        const scalar_loop_batch mapped = {.action = action, .input = batch, .count = count, .budget = budget};
        return evaluate_map_batches(context, &mapped, outcome);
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
    scalar_item_mapping mapping = {.action = &action, .input = input, .count = count, .builder = builder};
    status = map_scalar_items(context, &mapping);
    if (status == SXML_STATUS_OK && mapping.is_complete) {
        status = sxml_sequence_builder_finish(builder, &outcome->result);
    }
    sxml_sequence_builder_destroy(builder);
    if (status != SXML_STATUS_OK || !mapping.is_complete) {
        return status;
    }
    status = sxml_dynamic_context_charge_steps(context, count * plan->instruction_count);
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(outcome->result);
    }
    outcome->handled = status == SXML_STATUS_OK;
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
        !find_scalar_action(context,
            (scalar_callback){.item = arguments[1].content, .kind = SXML_SCALAR_CALLBACK_ITEM_AND_POSITION},
            &predicate->action)) {
        return false;
    }
    const sxml_scalar_plan *plan = predicate->action.plan;
    if (plan->scans_tree || plan->maximum_inline_depth != 0 ||
        !is_batch_program(&predicate->action, SXML_SCALAR_RESULT_BOOLEAN) ||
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
    scalar_frame constants;
    sxml_scalar_range_request request;
    return read_affine_input(predicate, &constants, &request) &&
           sxml_scalar_select_range(predicate->action.plan, &request, selection);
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
    sxml_scalar_loop_plan compiled;
    sxml_status status = sxml_compile_scalar_loop(context->allocator,
        &(sxml_scalar_loop_request){.owner = request->owner, .operation = SXML_SCALAR_LOOP_FILTER,
            .focus.context_value = focus.context_position, .body = request->predicate}, &compiled);
    sxml_scalar_plan *plan = compiled.plan;
    if (status != SXML_STATUS_OK || plan == NULL) {
        return status;
    }
    const sxml_scalar_loop_captures *captures = &compiled.captures;
    scalar_loop_batch positions = {
        .action = {.function = request->owner, .plan = plan, .capture_count = captures->count},
        .input = {.first = 1, .step = 1}, .count = request->size, .budget = budget};
    bool eligible = context->maximum_evaluation_depth - context->evaluation_depth > plan->maximum_inline_depth;
    for (uint8_t capture_index = 0; eligible && capture_index < captures->count; ++capture_index) {
        const sxml_ir_atom source = captures->bindings[capture_index].source;
        positions.action.capture_slots[capture_index] = captures->bindings[capture_index].register_index;
        if (source.atom_kind == SXML_IR_ATOM_KIND_SLOT && source.slot.value == focus.context_size.value) {
            positions.action.captures[capture_index] = integer_value((int64_t)request->size);
        } else {
            sxml_sequence value;
            eligible = request->read_capture(context, source, &value) &&
                       read_value(value.content, &positions.action.captures[capture_index]);
        }
    }
    if (eligible && is_batch_program(&positions.action, SXML_SCALAR_RESULT_BOOLEAN) &&
        select_integer_range(&positions, &outcome->ranges)) {
        outcome->handled = true;
        for (size_t span_index = 0; span_index < outcome->ranges.count; ++span_index) {
            if (outcome->ranges.spans[span_index].stride != 1) {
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

/* One span of the positions a predicate selected from a range input. */
typedef struct scalar_selected_span {
    const scalar_batch_input *input;
    sxml_scalar_range_span span;
} scalar_selected_span;

static sxml_status make_selected_range(sxml_item_heap *heap, scalar_selected_span selected_span,
                                       sxml_sequence *result) {
    const scalar_batch_input input = *selected_span.input;
    const sxml_scalar_range_span span = selected_span.span;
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

/* The spans a predicate selected from a range input. */
typedef struct scalar_selected_ranges {
    const scalar_batch_input *input;
    const sxml_scalar_range_selection *selection;
} scalar_selected_ranges;

static sxml_status finish_range_filter(sxml_dynamic_context *context, scalar_selected_ranges selected,
                                       sxml_sequence *result) {
    const sxml_scalar_range_selection *selection = selected.selection;
    if (selection->count == 0) {
        *result = sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    if (selection->count == 1) {
        return make_selected_range(context->item_heap,
            (scalar_selected_span){.input = selected.input, .span = selection->spans[0]}, result);
    }
    sxml_sequence parts[2] = {0};
    sxml_status status = make_selected_range(context->item_heap,
        (scalar_selected_span){.input = selected.input, .span = selection->spans[0]}, &parts[0]);
    if (status == SXML_STATUS_OK) {
        status = make_selected_range(context->item_heap,
            (scalar_selected_span){.input = selected.input, .span = selection->spans[1]}, &parts[1]);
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
                                            sxml_scalar_outcome *outcome) {
    sxml_scalar_range_selection selection;
    if (select_integer_range(predicate, &selection)) {
        sxml_status status = charge_range_selection(context, &predicate->action);
        if (status == SXML_STATUS_OK) {
            status = finish_range_filter(context,
                (scalar_selected_ranges){.input = &predicate->input, .selection = &selection}, &outcome->result);
        }
        outcome->handled = status == SXML_STATUS_OK;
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
    const bool completed = run_scalar_batches(predicate, &output);
    if (completed && nodes != NULL) {
        sxml_stored_node_span selected = *nodes;
        selected.numbers = selected_numbers;
        selected.count = output.selection_count;
        status = sxml_sequence_make_stored_node_vector(context->item_heap, selected, &outcome->result);
    } else {
        status = completed ? sxml_sequence_builder_finish(builder, &outcome->result) : output.status;
    }
    if (selected_numbers != NULL) {
        sxml_allocator_release(context->allocator, selected_numbers);
    }
    sxml_sequence_builder_destroy(builder);
    if (status == SXML_STATUS_OK && completed) {
        const uint64_t operations = predicate->action.plan->instruction_count;
        status = sxml_dynamic_context_charge_steps(context, predicate->count * operations);
        if (status != SXML_STATUS_OK) {
            sxml_sequence_release(outcome->result);
        }
        outcome->handled = status == SXML_STATUS_OK;
    }
    return status;
}

sxml_status sxml_evaluate_scalar_filter(const sxml_function_call *call, sxml_scalar_outcome *outcome) {
    outcome->handled = false;
    scalar_loop_batch predicate;
    return prepare_batch_predicate(call, &predicate)
        ? evaluate_filter_batches(call->dynamic_context, &predicate, outcome) : SXML_STATUS_OK;
}

/* A some or every expression over a batch predicate. */
typedef struct scalar_quantification {
    const scalar_loop_batch *predicate;
    bool every;
} scalar_quantification;

static sxml_status evaluate_quantifier_batches(sxml_dynamic_context *context,
                                                scalar_quantification quantification,
                                                sxml_scalar_outcome *outcome) {
    const scalar_loop_batch *predicate = quantification.predicate;
    const bool every = quantification.every;
    sxml_scalar_range_selection selection;
    if (select_integer_range(predicate, &selection)) {
        uint64_t selected = 0;
        for (size_t span_index = 0; span_index < selection.count; ++span_index) {
            selected += selection.spans[span_index].count;
        }
        const sxml_status status = charge_range_selection(context, &predicate->action);
        if (status == SXML_STATUS_OK) {
            const bool truth = every ? selected == predicate->count : selected != 0;
            outcome->result = sxml_sequence_from_item(truth ? sxml_atomic_item_true() : sxml_atomic_item_false());
            outcome->handled = true;
        }
        return status;
    }
    if (!fits_batch_budget(predicate)) {
        return SXML_STATUS_OK;
    }
    scalar_batch_output output = {.stop_for = !every};
    /* Overflow or a failed division in any lane replays the ordinary
       order, where an earlier item may already decide the answer. */
    if (!run_scalar_batches(predicate, &output)) {
        return SXML_STATUS_OK;
    }
    const uint64_t read_count = output.stop_after == 0 ? predicate->count : output.stop_after;
    const uint64_t operations = predicate->action.plan->instruction_count;
    const sxml_status status = sxml_dynamic_context_charge_steps(context, read_count * operations);
    if (status == SXML_STATUS_OK) {
        const bool truth = output.stop_after == 0 ? every : !every;
        outcome->result = sxml_sequence_from_item(truth ? sxml_atomic_item_true() : sxml_atomic_item_false());
        outcome->handled = true;
    }
    return status;
}

sxml_status sxml_evaluate_scalar_quantifier(const sxml_function_call *call, sxml_scalar_loop_operation quantifier,
                                            sxml_scalar_outcome *outcome) {
    outcome->handled = false;
    scalar_loop_batch predicate;
    return prepare_batch_predicate(call, &predicate)
        ? evaluate_quantifier_batches(call->dynamic_context,
              (scalar_quantification){.predicate = &predicate, .every = quantifier == SXML_SCALAR_LOOP_EVERY},
              outcome)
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
    sxml_scalar_loop_plan compiled;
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
        sxml_allocator_release(context->allocator, cache->entries[index].compiled.plan);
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
    const sxml_status status = sxml_compile_scalar_loop(context->allocator, &loop, &compiled.compiled);
    if (status == SXML_STATUS_OK) {
        sxml_allocator_release(context->allocator, entry->compiled.plan);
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
    for (uint8_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
        const sxml_scalar_instruction instruction = plan->instructions[instruction_index];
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
    for (uint8_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
        const sxml_scalar_instruction instruction = plan->instructions[instruction_index];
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
    const sxml_scalar_plan *plan = request->entry->compiled.plan;
    const uint64_t cost_per_item = 16 + (uint64_t)plan->instruction_count * 8;
    if (request->count > request->budget / cost_per_item) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    double columns[SXML_SCALAR_MAX_SLOTS][SXML_SCALAR_BATCH_SIZE];
    const uint8_t *constants = (const uint8_t *)(plan->instructions + plan->instruction_count);
    for (uint8_t index = 0; index < plan->constant_count; ++index) {
        double value;
        memcpy(&value, constants + (size_t)index * sizeof(value), sizeof(value));
        for (size_t lane_index = 0; lane_index < SXML_SCALAR_BATCH_SIZE; ++lane_index) {
            columns[plan->first_constant + index][lane_index] = value;
        }
    }
    uint32_t promoted = plan->promoted_constants;
    const sxml_scalar_loop_captures *captures = &request->entry->compiled.captures;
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
        for (size_t lane_index = 0; lane_index < SXML_SCALAR_BATCH_SIZE; ++lane_index) {
            columns[capture->register_index][lane_index] = number;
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

sxml_status sxml_evaluate_scalar_loop(sxml_dynamic_context *context, const sxml_scalar_loop_request *loop,
                                      sxml_scalar_outcome *outcome) {
    const sxml_ir_function *owner = loop->owner;
    const sxml_scalar_capture_reader read_capture = loop->read_capture;
    outcome->handled = false;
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
    if (status != SXML_STATUS_OK || entry->compiled.plan == NULL) {
        return status;
    }
    const sxml_scalar_plan *plan = entry->compiled.plan;
    const sxml_scalar_loop_captures *captures = &entry->compiled.captures;
    if (context->maximum_evaluation_depth - context->evaluation_depth <= plan->maximum_inline_depth) {
        if (entry == &temporary) {
            sxml_allocator_release(context->allocator, temporary.compiled.plan);
        }
        return SXML_STATUS_OK;
    }
    if (doubles != NULL) {
        status = evaluate_double_loop(context,
            &(scalar_double_loop_execution){.entry = entry, .input = doubles, .read_capture = read_capture,
                                            .count = (size_t)count, .budget = budget}, &outcome->result);
        if (entry == &temporary) {
            sxml_allocator_release(context->allocator, temporary.compiled.plan);
        }
        outcome->handled = status == SXML_STATUS_OK;
        return status == SXML_STATUS_INVALID_ARGUMENT ? SXML_STATUS_OK : status;
    }
    scalar_loop_batch batches = {
        .action = {.function = owner, .plan = plan,
                   .passes_position = loop->focus.context_position.value != 0, .capture_count = captures->count},
        .input = batch, .count = count, .budget = budget};
    for (uint8_t capture_index = 0; capture_index < captures->count; ++capture_index) {
        sxml_sequence value;
        if (!read_capture(context, captures->bindings[capture_index].source, &value) ||
            !read_value(value.content, &batches.action.captures[capture_index])) {
            if (entry == &temporary) {
                sxml_allocator_release(context->allocator, temporary.compiled.plan);
            }
            return SXML_STATUS_OK;
        }
        batches.action.capture_slots[capture_index] = captures->bindings[capture_index].register_index;
    }
    const scalar_result_type result_type =
        loop->operation != SXML_SCALAR_LOOP_MAP && loop->operation != SXML_SCALAR_LOOP_SUM
        ? SXML_SCALAR_RESULT_BOOLEAN : SXML_SCALAR_RESULT_INTEGER;
    if (plan->scans_tree == (batch.nodes != NULL) && is_batch_program(&batches.action, result_type)) {
        switch (loop->operation) {
        case SXML_SCALAR_LOOP_SUM:
            outcome->handled = batch.nodes != NULL ? evaluate_batch_sum(context, &batches, &outcome->result)
                                                   : evaluate_polynomial_sum(context, &batches, &outcome->result);
            break;
        case SXML_SCALAR_LOOP_MAP:
            status = evaluate_map_batches(context, &batches, outcome);
            break;
        case SXML_SCALAR_LOOP_FILTER:
            status = evaluate_filter_batches(context, &batches, outcome);
            break;
        case SXML_SCALAR_LOOP_SOME:
        case SXML_SCALAR_LOOP_EVERY:
            status = evaluate_quantifier_batches(context,
                (scalar_quantification){.predicate = &batches, .every = loop->operation == SXML_SCALAR_LOOP_EVERY},
                outcome);
            break;
        }
    }
    if (entry == &temporary) {
        sxml_allocator_release(context->allocator, temporary.compiled.plan);
    }
    return status;
}

sxml_status sxml_evaluate_attribute_string_projection(
    sxml_dynamic_context *context, const sxml_scalar_loop_request *loop, sxml_scalar_outcome *outcome) {
    outcome->handled = false;
    uint64_t budget;
    sxml_stored_node_span nodes;
    sxml_name_identifier name;
    if (!uses_default_frame_limits(context) || !sxml_dynamic_context_plan_budget(context, &budget) ||
        !read_batch_nodes(context, loop->input, &nodes) ||
        nodes.count < 128 || nodes.count > budget / 24 ||
        !sxml_describe_attribute_string_projection(loop, &name)) {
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
        if (!sxml_arena_flat_untyped_attribute(row, (sxml_attribute_probe){.name = name, .offset_hint = &hint},
                                               &text)) {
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
                (sxml_item_view){.items = items, .item_count = produced}, &outcome->result);
            outcome->handled = status == SXML_STATUS_OK;
        }
    }
    if (!outcome->handled) {
        for (size_t item_index = 0; item_index < produced; ++item_index) {
            sxml_item_release(items[item_index]);
        }
    }
    sxml_allocator_release(context->allocator, memory);
    return status;
}
