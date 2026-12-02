#include "scalar_plan_internal.h"
#include "operator_internal.h"

/* An integer register is affine in the position, with both endpoints
   computed using ordinary checked arithmetic. Every intermediate value
   lies between the endpoints. */
typedef struct affine_value {
    int64_t first;
    int64_t last;
} affine_value;

typedef struct affine_comparison {
    affine_value left;
    affine_value right;
    sxml_ir_binary_operator operator;
} affine_comparison;

static bool calculate_endpoints(sxml_arithmetic_operator operator, affine_value left,
                                affine_value right, affine_value *result) {
    if (operator == SXML_ARITHMETIC_OPERATOR_MULTIPLY) {
        if (left.first != left.last && right.first != right.last) {
            return false;
        }
    } else if (operator != SXML_ARITHMETIC_OPERATOR_ADD &&
               operator != SXML_ARITHMETIC_OPERATOR_SUBTRACT) {
        return false;
    }
    return sxml_operator_inline_integer_value(operator, left.first, right.first, &result->first) &&
           sxml_operator_inline_integer_value(operator, left.last, right.last, &result->last);
}

typedef struct affine_search {
    int64_t left_start;
    int64_t left_step;
    int64_t right_start;
    int64_t right_step;
    uint64_t count;
    bool reversed;
} affine_search;

/* Find the first position with left >= right (or left > right), in the
   direction in which their difference increases. */
static uint64_t comparison_boundary(const affine_search *search, bool strict) {
    uint64_t low = 0;
    uint64_t high = search->count;
    while (low < high) {
        const uint64_t middle = low + (high - low) / 2;
        const int64_t index = (int64_t)(search->reversed ? search->count - 1 - middle : middle);
        /* The endpoint difference fits and includes every indexed
           product. Each addition is between the proved endpoints. */
        const int64_t left = search->left_start + search->left_step * index;
        const int64_t right = search->right_start + search->right_step * index;
        if (left < right || (strict && left == right)) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low;
}

static void append_span(sxml_scalar_range_selection *selection, const affine_search *search,
                         uint64_t start, uint64_t end) {
    if (start < end) {
        selection->spans[selection->count++] = search->reversed
            ? (sxml_scalar_range_span){search->count - end, search->count - start}
            : (sxml_scalar_range_span){start, end};
    }
}

static bool select_comparison(affine_comparison comparison, uint64_t count,
                               sxml_scalar_range_selection *selection) {
    int64_t left_difference, right_difference;
    if (!sxml_integer_subtract_fits(comparison.left.last, comparison.left.first, &left_difference) ||
        !sxml_integer_subtract_fits(comparison.right.last, comparison.right.first, &right_difference)) {
        return false;
    }
    const affine_search search = {
        .left_start = comparison.left.first, .left_step = left_difference / (int64_t)(count - 1),
        .right_start = comparison.right.first, .right_step = right_difference / (int64_t)(count - 1),
        .count = count, .reversed = left_difference < right_difference,
    };
    switch ((unsigned)comparison.operator) {
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
        append_span(selection, &search, comparison_boundary(&search, false),
                                         comparison_boundary(&search, true));
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL: {
        const uint64_t lower = comparison_boundary(&search, false);
        const uint64_t upper = comparison_boundary(&search, true);
        if (lower == upper) {
            append_span(selection, &search, 0, count);
        } else if (search.reversed) {
            append_span(selection, &search, upper, count);
            append_span(selection, &search, 0, lower);
        } else {
            append_span(selection, &search, 0, lower);
            append_span(selection, &search, upper, count);
        }
        break;
    }
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
        append_span(selection, &search, 0, comparison_boundary(&search, false));
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
        append_span(selection, &search, 0, comparison_boundary(&search, true));
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
        append_span(selection, &search, comparison_boundary(&search, true), count);
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
        append_span(selection, &search, comparison_boundary(&search, false), count);
        break;
    default:
        return false;
    }
    return true;
}

typedef struct affine_result {
    affine_value value;
    affine_comparison comparison;
    bool is_comparison;
} affine_result;

static bool analyze_range(const sxml_scalar_plan *plan, const sxml_scalar_range_request *request,
                           affine_result *result) {
    if (request->count < 2 || request->count > INT64_MAX) {
        return false;
    }
    affine_value values[SXML_SCALAR_MAX_SLOTS] = {0};
    for (uint8_t slot = 1; slot < SXML_SCALAR_MAX_SLOTS; ++slot) {
        if ((request->fixed_slots & (UINT32_C(1) << slot)) != 0) {
            const int64_t literal = request->fixed_values[slot];
            values[slot] = (affine_value){literal, literal};
        }
    }
    values[1] = (affine_value){request->first, request->last};
    if (request->passes_position) {
        values[2] = (affine_value){1, (int64_t)request->count};
    }
    affine_comparison comparison = {0};
    bool has_comparison = false;
    uint32_t comparison_slots = 0;
    for (uint8_t pc = 0; pc < plan->instruction_count; ++pc) {
        const sxml_scalar_instruction instruction = plan->instructions[pc];
        const uint32_t output = UINT32_C(1) << instruction.output;
        const bool left_is_comparison = (comparison_slots & (UINT32_C(1) << instruction.left)) != 0;
        switch ((unsigned)instruction.opcode) {
        case SXML_SCALAR_COPY:
        case SXML_SCALAR_CHECK_INTEGER:
        case SXML_SCALAR_CHECK_BOOLEAN:
            values[instruction.output] = values[instruction.left];
            comparison_slots = (comparison_slots & ~output) | (left_is_comparison ? output : 0);
            break;
        case SXML_SCALAR_ARITHMETIC:
            if (!calculate_endpoints((sxml_arithmetic_operator)instruction.operation,
                   values[instruction.left], values[instruction.right], &values[instruction.output])) {
                return false;
            }
            comparison_slots &= ~output;
            break;
        case SXML_SCALAR_COMPARE:
            if (has_comparison) {
                return false;
            }
            comparison = (affine_comparison){.left = values[instruction.left],
                .right = values[instruction.right], .operator = (sxml_ir_binary_operator)instruction.operation};
            has_comparison = true;
            comparison_slots |= output;
            break;
        case SXML_SCALAR_RETURN:
            *result = (affine_result){.value = values[instruction.output], .comparison = comparison,
                                      .is_comparison = (comparison_slots & output) != 0};
            return true;
        default:
            return false;
        }
    }
    return false;
}

bool sxml_scalar_select_range(const sxml_scalar_plan *plan, const sxml_scalar_range_request *request,
                              sxml_scalar_range_selection *selection) {
    *selection = (sxml_scalar_range_selection){0};
    affine_result proof;
    if (!analyze_range(plan, request, &proof)) {
        return false;
    }
    if (proof.is_comparison) {
        return select_comparison(proof.comparison, request->count, selection);
    }
    if (proof.value.first != 0) {
        selection->spans[0] = (sxml_scalar_range_span){0, request->count};
        selection->count = 1;
    }
    return true;
}

bool sxml_scalar_project_range(const sxml_scalar_plan *plan, const sxml_scalar_range_request *request,
                               int64_t *first, int64_t *step) {
    affine_result proof;
    int64_t difference;
    if (!analyze_range(plan, request, &proof) || proof.is_comparison ||
        !sxml_integer_subtract_fits(proof.value.last, proof.value.first, &difference)) {
        return false;
    }
    *first = proof.value.first;
    *step = difference / (int64_t)(request->count - 1);
    return true;
}
