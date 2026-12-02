#include "scalar_plan_internal.h"
#include "operator_internal.h"

/* A register denotes an affine integer, optionally reduced by a final
   modulo. Both endpoints are checked before any reduction. */
typedef struct affine_value {
    int64_t first;
    int64_t last;
    int64_t modulus;
} affine_value;

typedef struct affine_comparison {
    affine_value left;
    affine_value right;
    sxml_ir_binary_operator operator;
} affine_comparison;

static bool calculate_endpoints(sxml_arithmetic_operator operator, affine_value left,
                                affine_value right, affine_value *result) {
    if (left.modulus != 0 || right.modulus != 0) {
        return false;
    }
    if (operator == SXML_ARITHMETIC_OPERATOR_MODULO) {
        /* A bounded modulus keeps the Euclidean solver in portable int64_t. */
        if (right.first != right.last || right.first == 0 ||
            right.first < -INT32_MAX || right.first > INT32_MAX) {
            return false;
        }
        *result = left;
        result->modulus = right.first < 0 ? -right.first : right.first;
        return true;
    }
    if (operator == SXML_ARITHMETIC_OPERATOR_MULTIPLY) {
        if (left.first != left.last && right.first != right.last) {
            return false;
        }
    } else if (operator != SXML_ARITHMETIC_OPERATOR_ADD &&
               operator != SXML_ARITHMETIC_OPERATOR_SUBTRACT) {
        return false;
    }
    result->modulus = 0;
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
        selection->spans[selection->count++] = (sxml_scalar_range_span){
            .start = search->reversed ? search->count - end : start,
            .count = end - start, .stride = 1};
    }
}

static int64_t positive_residue(int64_t value, int64_t modulus) {
    const int64_t remainder = value % modulus;
    return remainder < 0 ? remainder + modulus : remainder;
}

/* Solve multiplier * position == target modulo modulus. Extended Euclid
   finds gcd(multiplier, modulus) and the coefficient of multiplier. */
static bool solve_congruence(int64_t multiplier, int64_t modulus, int64_t target,
                              uint64_t *first, uint64_t *period) {
    int64_t remaining = modulus;
    int64_t candidate = multiplier;
    int64_t coefficient = 0;
    int64_t next_coefficient = 1;
    while (candidate != 0) {
        const int64_t quotient = remaining / candidate;
        const int64_t next = remaining % candidate;
        const int64_t updated = coefficient - quotient * next_coefficient;
        remaining = candidate;
        candidate = next;
        coefficient = next_coefficient;
        next_coefficient = updated;
    }
    if (target % remaining != 0) {
        return false;
    }
    const int64_t reduced_modulus = modulus / remaining;
    *first = (uint64_t)positive_residue(coefficient * (target / remaining), reduced_modulus);
    *period = (uint64_t)reduced_modulus;
    return true;
}

static bool select_residue(affine_value numerator, affine_value target, uint64_t count,
                            sxml_scalar_range_selection *selection) {
    int64_t difference;
    if (target.modulus != 0 || target.first != target.last ||
        !sxml_integer_subtract_fits(numerator.last, numerator.first, &difference)) {
        return false;
    }
    const int64_t modulus = numerator.modulus;
    if (target.first <= -modulus || target.first >= modulus) {
        return true;
    }
    const int64_t step = difference / (int64_t)(count - 1);
    const int64_t remaining = positive_residue(target.first - positive_residue(numerator.first, modulus), modulus);
    uint64_t phase;
    uint64_t period;
    if (!solve_congruence(positive_residue(step, modulus), modulus, remaining, &phase, &period)) {
        return true;
    }
    uint64_t start = 0;
    uint64_t end = count;
    if (target.first != 0) {
        /* XPath's remainder has the dividend's sign. The congruence
           already handles zero. Other targets must also match its sign. */
        const affine_search search = {.left_start = numerator.first, .left_step = step,
                                      .count = count, .reversed = step < 0};
        const bool positive = target.first > 0;
        const uint64_t boundary = comparison_boundary(&search, positive);
        if (positive == search.reversed) {
            end = search.reversed ? count - boundary : boundary;
        } else {
            start = search.reversed ? count - boundary : boundary;
        }
    }
    const uint64_t first = start + (phase + period - start % period) % period;
    if (first < end) {
        selection->spans[0] = (sxml_scalar_range_span){
            .start = first, .count = (end - 1 - first) / period + 1, .stride = period};
        selection->count = 1;
    }
    return true;
}

static bool select_comparison(affine_comparison comparison, uint64_t count,
                               sxml_scalar_range_selection *selection) {
    if (comparison.left.modulus != 0 || comparison.right.modulus != 0) {
        if (comparison.operator != SXML_IR_BINARY_OPERATOR_VALUE_EQUAL) {
            return false;
        }
        return comparison.left.modulus != 0 ? select_residue(comparison.left, comparison.right, count, selection)
                                           : select_residue(comparison.right, comparison.left, count, selection);
    }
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
            values[slot] = (affine_value){.first = literal, .last = literal};
        }
    }
    values[1] = (affine_value){.first = request->first, .last = request->last};
    if (request->passes_position) {
        values[2] = (affine_value){.first = 1, .last = (int64_t)request->count};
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
        selection->spans[0] = (sxml_scalar_range_span){.count = request->count, .stride = 1};
        selection->count = 1;
    }
    return true;
}

bool sxml_scalar_project_range(const sxml_scalar_plan *plan, const sxml_scalar_range_request *request,
                               int64_t *first, int64_t *step, int64_t *modulus) {
    affine_result proof;
    int64_t difference;
    if (!analyze_range(plan, request, &proof) || proof.is_comparison ||
        !sxml_integer_subtract_fits(proof.value.last, proof.value.first, &difference)) {
        return false;
    }
    *first = proof.value.first;
    *step = difference / (int64_t)(request->count - 1);
    *modulus = proof.value.modulus;
    return true;
}
