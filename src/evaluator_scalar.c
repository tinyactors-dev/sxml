#include "scalar_plan_internal.h"

#include "cast_internal.h"
#include "evaluator_internal.h"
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
    uint8_t pc;
    bool folding;
} scalar_frame;

typedef struct scalar_stack {
    scalar_frame *frames;
    size_t capacity;
    size_t depth;
} scalar_stack;

static uint32_t bit(uint8_t slot) {
    return UINT32_C(1) << slot;
}

static void set_value(scalar_frame *frame, uint8_t destination, int64_t value,
                       bool is_boolean) {
    frame->values[destination] = value;
    frame->booleans = (frame->booleans & ~bit(destination)) |
                      (is_boolean ? bit(destination) : 0);
}

static bool inline_integer(sxml_arithmetic_operator operator, int64_t left, int64_t right,
                           int64_t *value) {
    sxml_sequence result;
    if (!sxml_operator_inline_integer_arithmetic(operator, left, right, &result)) {
        return false;
    }
    *value = result.content.payload.integer;
    return true;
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

static bool run(sxml_dynamic_context *context, const sxml_ir_function *function,
                 scalar_stack *stack, scalar_frame *local, uint64_t *visited, int64_t *result) {
    const sxml_scalar_plan *plan = function->scalar_plan;
    for (;;) {
        scalar_frame *frame = &stack->frames[stack->depth - 1];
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
        case SXML_SCALAR_CONSTANT:
            set_value(frame, output, instruction.operand.integer, instruction.operation != 0);
            break;
        case SXML_SCALAR_CAST_ATTRIBUTE:
            if (!read_attribute(frame->node, instruction.operand.name, &value)) {
                return false;
            }
            set_value(frame, output, value, false);
            break;
        case SXML_SCALAR_ARITHMETIC:
            if ((booleans & (bit(left) | bit(right))) != 0 ||
                !inline_integer((sxml_arithmetic_operator)instruction.operation,
                                frame->values[left], frame->values[right], &value)) {
                return false;
            }
            set_value(frame, output, value, false);
            break;
        case SXML_SCALAR_COMPARE:
            if (((booleans >> left) ^ (booleans >> right)) & 1U) {
                return false;
            }
            set_value(frame, output, compare_values((sxml_ir_binary_operator)instruction.operation,
                frame->values[left], frame->values[right]), true);
            break;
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
            if (stack->depth >= context->maximum_evaluation_depth - context->evaluation_depth ||
                (stack->depth == stack->capacity && !grow_stack(context->allocator, stack, local))) {
                return false;
            }
            frame = &stack->frames[stack->depth - 1];
            frame->pc -= 1;
            scalar_frame *next = &stack->frames[stack->depth++];
            next->node = child;
            next->pc = 0;
            next->folding = false;
            next->booleans = 0;
            const uint8_t inputs[] = {left, right, instruction.operation};
            for (uint8_t slot = 2; slot <= function->parameter_count; ++slot) {
                const uint8_t input = inputs[slot - 2];
                set_value(next, slot, frame->values[input], (booleans & bit(input)) != 0);
            }
            *visited += 1;
            break;
        }
        case SXML_SCALAR_RETURN:
            if ((booleans & bit(output)) != 0) {
                return false;
            }
            value = frame->values[output];
            if (--stack->depth == 0) {
                *result = value;
                return true;
            }
            frame = &stack->frames[stack->depth - 1];
            const uint8_t sum = plan->instructions[frame->pc].output;
            if (!inline_integer(SXML_ARITHMETIC_OPERATOR_ADD, frame->values[sum], value,
                                &frame->values[sum])) {
                return false;
            }
            break;
        }
    }
}

bool sxml_evaluate_scalar_function(sxml_dynamic_context *context,
                                    const sxml_ir_function *function,
                                    const sxml_sequence *arguments,
                                    sxml_sequence *result) {
    if (context->maximum_evaluation_step_count != SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_STEP_COUNT ||
        context->maximum_evaluation_depth != SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH ||
        context->maximum_frame_slot_count != 0 ||
        context->evaluation_depth >= context->maximum_evaluation_depth) {
        return false;
    }
    sxml_node_reference node;
    if (arguments[0].content.representation != SXML_ITEM_REPRESENTATION_NODE ||
        sxml_item_get_node(arguments[0].content, &node) != SXML_STATUS_OK ||
        node.namespace_number != 0 || !node.tree->is_completed_arena ||
        node.tree->name_pool != sxml_item_heap_get_name_pool(context->item_heap)) {
        return false;
    }
    /* Every reached node can start at most one recursive fold. Bound the
       original IR cost before speculating, and charge for work on success. */
    const uint64_t per_node = 16 + (uint64_t)function->scalar_plan->instruction_count * 8;
    if (node.tree->node_count * per_node >
        context->maximum_evaluation_step_count - context->evaluation_step_count) {
        return false;
    }

    scalar_frame local[16];
    local[0].node = node;
    local[0].pc = 0;
    local[0].booleans = 0;
    local[0].folding = false;
    for (uint8_t slot = 2; slot <= function->parameter_count; ++slot) {
        const sxml_item item = arguments[slot - 1].content;
        if (item.representation == SXML_ITEM_REPRESENTATION_BOOLEAN) {
            sxml_atomic_datum datum;
            if (sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK) {
                return false;
            }
            set_value(local, slot, datum.datum_details.boolean, true);
        } else if (item.representation == SXML_ITEM_REPRESENTATION_INTEGER &&
                   sxml_item_get_type_annotation(item).index == SXML_TYPE_XS_INTEGER) {
            set_value(local, slot, item.payload.integer, false);
        } else {
            return false;
        }
    }

    scalar_stack stack = {.frames = local, .capacity = sizeof(local) / sizeof(*local), .depth = 1};
    uint64_t visited = 1;
    int64_t value;
    const bool success = run(context, function, &stack, local, &visited, &value);
    if (stack.frames != local) {
        sxml_allocator_release(context->allocator, stack.frames);
    }
    if (!success || sxml_dynamic_context_charge_steps(
            context, visited * function->scalar_plan->instruction_count) != SXML_STATUS_OK) {
        return false;
    }
    *result = sxml_sequence_from_item(sxml_atomic_item_from_integer(value));
    return true;
}
