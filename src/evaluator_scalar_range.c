#include "scalar_plan_internal.h"
#include "operator_internal.h"
#include "xdm_internal.h"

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

typedef struct affine_operands {
    affine_value left;
    affine_value right;
} affine_operands;

static bool calculate_endpoints(sxml_arithmetic_operator operator, affine_operands operands,
                                affine_value *result) {
    const affine_value left = operands.left;
    const affine_value right = operands.right;
    if (left.first == left.last && right.first == right.last) {
        const int64_t left_value = left.modulus == 0 ? left.first : left.first % left.modulus;
        const int64_t right_value = right.modulus == 0 ? right.first : right.first % right.modulus;
        int64_t value;
        if (!sxml_operator_inline_integer_value(operator, (sxml_integer_operands){.left_operand = left_value, .right_operand = right_value}, &value)) {
            return false;
        }
        *result = (affine_value){.first = value, .last = value};
        return true;
    }
    if (operator == SXML_ARITHMETIC_OPERATOR_MODULO) {
        /* A bounded modulus keeps the Euclidean solver in portable int64_t. */
        if (right.modulus != 0 || right.first != right.last || right.first == 0 ||
            right.first < -INT32_MAX || right.first > INT32_MAX) {
            return false;
        }
        const int64_t modulus = right.first < 0 ? -right.first : right.first;
        if (left.modulus != 0 && modulus < left.modulus && left.modulus % modulus != 0) {
            return false;
        }
        *result = left;
        if (left.modulus == 0 || modulus < left.modulus) {
            result->modulus = modulus;
        }
        return true;
    }
    if (left.modulus != 0 || right.modulus != 0) {
        return false;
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
    return sxml_operator_inline_integer_value(operator, (sxml_integer_operands){.left_operand = left.first, .right_operand = right.first}, &result->first) &&
           sxml_operator_inline_integer_value(operator, (sxml_integer_operands){.left_operand = left.last, .right_operand = right.last}, &result->last);
}

typedef struct affine_search {
    int64_t left_start;
    int64_t left_step;
    int64_t right_start;
    int64_t right_step;
    uint64_t count;
    bool reversed;
} affine_search;

/* Which boundary a search finds: the first position where left reaches
   right (left >= right) or exceeds it (left > right). */
typedef enum affine_boundary {
    SXML_AFFINE_BOUNDARY_REACHES,
    SXML_AFFINE_BOUNDARY_EXCEEDS,
} affine_boundary;

/* Find the first position at the boundary, in the direction in which the
   difference of left and right increases. */
static uint64_t comparison_boundary(const affine_search *search, affine_boundary boundary) {
    const bool strict = boundary == SXML_AFFINE_BOUNDARY_EXCEEDS;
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

/* Positions start to end, end excluded, in the search's direction. */
typedef struct search_interval {
    uint64_t start;
    uint64_t end;
} search_interval;

static void append_span(sxml_scalar_range_selection *selection, const affine_search *search,
                         search_interval interval) {
    if (interval.start < interval.end) {
        selection->spans[selection->count++] = (sxml_scalar_range_span){
            .start = search->reversed ? search->count - interval.end : interval.start,
            .count = interval.end - interval.start, .stride = 1};
    }
}

/* The positions of count inputs where a reduced affine numerator equals
   a constant target. */
typedef struct residue_search {
    affine_value numerator;
    affine_value target;
    uint64_t count;
} residue_search;

static bool select_residue(residue_search search, sxml_scalar_range_selection *selection) {
    const affine_value numerator = search.numerator;
    const affine_value target = search.target;
    const uint64_t count = search.count;
    int64_t difference;
    if (target.modulus != 0 || target.first != target.last ||
        !sxml_integer_subtract_fits(numerator.last, numerator.first, &difference)) {
        return false;
    }
    const sxml_integer_formula formula = {.numerator = {.first = numerator.first,
        .step = difference / (int64_t)(count - 1), .count = count}, .modulus = numerator.modulus};
    sxml_index_progression matches;
    if (!sxml_integer_formula_find(formula, target.first, &matches)) {
        return false;
    }
    if (matches.count != 0) {
        selection->spans[0] = (sxml_scalar_range_span){
            .start = matches.start, .count = matches.count, .stride = matches.stride};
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
        return comparison.left.modulus != 0
            ? select_residue((residue_search){.numerator = comparison.left, .target = comparison.right,
                                              .count = count}, selection)
            : select_residue((residue_search){.numerator = comparison.right, .target = comparison.left,
                                              .count = count}, selection);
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
        append_span(selection, &search,
                    (search_interval){.start = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_REACHES),
                                      .end = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_EXCEEDS)});
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL: {
        const uint64_t lower = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_REACHES);
        const uint64_t upper = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_EXCEEDS);
        if (lower == upper) {
            append_span(selection, &search, (search_interval){.start = 0, .end = count});
        } else if (search.reversed) {
            append_span(selection, &search, (search_interval){.start = upper, .end = count});
            append_span(selection, &search, (search_interval){.start = 0, .end = lower});
        } else {
            append_span(selection, &search, (search_interval){.start = 0, .end = lower});
            append_span(selection, &search, (search_interval){.start = upper, .end = count});
        }
        break;
    }
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
        append_span(selection, &search, (search_interval){
            .start = 0, .end = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_REACHES)});
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
        append_span(selection, &search, (search_interval){
            .start = 0, .end = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_EXCEEDS)});
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
        append_span(selection, &search, (search_interval){
            .start = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_EXCEEDS), .end = count});
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
        append_span(selection, &search, (search_interval){
            .start = comparison_boundary(&search, SXML_AFFINE_BOUNDARY_REACHES), .end = count});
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
    for (size_t register_index = 1; register_index < SXML_SCALAR_MAX_SLOTS; ++register_index) {
        if ((request->fixed_slots & (UINT32_C(1) << register_index)) != 0) {
            const int64_t literal = request->fixed_values[register_index];
            values[register_index] = (affine_value){.first = literal, .last = literal};
        }
    }
    values[1] = (affine_value){.first = request->first, .last = request->last,
                                .modulus = request->input_modulus};
    if (request->passes_position) {
        values[2] = (affine_value){.first = 1, .last = (int64_t)request->count};
    }
    affine_comparison comparison = {0};
    bool has_comparison = false;
    uint32_t comparison_slots = 0;
    for (size_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
        const sxml_scalar_instruction instruction = plan->instructions[instruction_index];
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
                   (affine_operands){.left = values[instruction.left], .right = values[instruction.right]},
                   &values[instruction.output])) {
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
                               sxml_integer_formula *projection) {
    affine_result proof;
    int64_t difference;
    if (!analyze_range(plan, request, &proof) || proof.is_comparison ||
        !sxml_integer_subtract_fits(proof.value.last, proof.value.first, &difference)) {
        return false;
    }
    *projection = (sxml_integer_formula){
        .numerator = {.first = proof.value.first, .step = difference / (int64_t)(request->count - 1),
                      .count = request->count},
        .modulus = proof.value.modulus};
    return true;
}

typedef struct scalar_interval {
    int64_t minimum;
    int64_t maximum;
} scalar_interval;

typedef struct scalar_interval_operands {
    scalar_interval left;
    scalar_interval right;
} scalar_interval_operands;

static scalar_interval bound_residue(scalar_interval input, int64_t divisor) {
    const int64_t limit = divisor - 1;
    if (input.minimum >= -limit && input.maximum <= limit) {
        return input;
    }
    return (scalar_interval){.minimum = input.minimum >= 0 ? 0 : -limit,
                             .maximum = input.maximum <= 0 ? 0 : limit};
}

static bool bound_arithmetic(sxml_arithmetic_operator operator, scalar_interval_operands operands,
                             scalar_interval *result) {
    const scalar_interval left = operands.left;
    const scalar_interval right = operands.right;
    switch ((unsigned)operator) {
    case SXML_ARITHMETIC_OPERATOR_ADD:
        return sxml_integer_add_fits(left.minimum, right.minimum, &result->minimum) &&
               sxml_integer_add_fits(left.maximum, right.maximum, &result->maximum);
    case SXML_ARITHMETIC_OPERATOR_SUBTRACT:
        return sxml_integer_subtract_fits(left.minimum, right.maximum, &result->minimum) &&
               sxml_integer_subtract_fits(left.maximum, right.minimum, &result->maximum);
    case SXML_ARITHMETIC_OPERATOR_MULTIPLY: {
        const int64_t left_ends[] = {left.minimum, left.maximum};
        const int64_t right_ends[] = {right.minimum, right.maximum};
        *result = (scalar_interval){.minimum = INT64_MAX, .maximum = INT64_MIN};
        for (size_t left_index = 0; left_index < 2; ++left_index) {
            for (size_t right_index = 0; right_index < 2; ++right_index) {
                int64_t product;
                if (!sxml_integer_multiply_fits(left_ends[left_index], right_ends[right_index], &product)) {
                    return false;
                }
                result->minimum = product < result->minimum ? product : result->minimum;
                result->maximum = product > result->maximum ? product : result->maximum;
            }
        }
        return true;
    }
    case SXML_ARITHMETIC_OPERATOR_INTEGER_DIVIDE:
    case SXML_ARITHMETIC_OPERATOR_MODULO:
        if (right.minimum != right.maximum || right.minimum <= 0) {
            return false;
        }
        *result = operator == SXML_ARITHMETIC_OPERATOR_MODULO ? bound_residue(left, right.minimum) :
            (scalar_interval){.minimum = left.minimum / right.minimum, .maximum = left.maximum / right.minimum};
        return true;
    default:
        return false;
    }
}

uint64_t sxml_scalar_prove_inline_arithmetic(const sxml_scalar_plan *plan,
                                           const sxml_scalar_range_request *request) {
    if (plan->has_branches || request->count == 0 || request->count > INT64_MAX || request->input_modulus < 0) {
        return 0;
    }
    scalar_interval values[SXML_SCALAR_MAX_SLOTS];
    for (size_t register_index = 1; register_index < SXML_SCALAR_MAX_SLOTS; ++register_index) {
        if ((request->fixed_slots & (UINT32_C(1) << register_index)) != 0) {
            const int64_t literal = request->fixed_values[register_index];
            values[register_index] = (scalar_interval){.minimum = literal, .maximum = literal};
        }
    }
    const bool is_ascending = request->first <= request->last;
    values[1] = (scalar_interval){.minimum = is_ascending ? request->first : request->last,
                                  .maximum = is_ascending ? request->last : request->first};
    if (request->input_modulus > 0) {
        values[1] = bound_residue(values[1], request->input_modulus);
    }
    uint32_t known = request->fixed_slots | (UINT32_C(1) << 1);
    if (request->passes_position) {
        values[2] = (scalar_interval){.minimum = 1, .maximum = (int64_t)request->count};
        known |= UINT32_C(1) << 2;
    }
    uint64_t proven = 0;
    for (size_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
        const sxml_scalar_instruction instruction = plan->instructions[instruction_index];
        const uint32_t output = UINT32_C(1) << instruction.output;
        const uint32_t left = UINT32_C(1) << instruction.left;
        const uint32_t right = UINT32_C(1) << instruction.right;
        if (instruction.opcode == SXML_SCALAR_ARITHMETIC && (known & (left | right)) == (left | right) &&
            bound_arithmetic((sxml_arithmetic_operator)instruction.operation,
                (scalar_interval_operands){.left = values[instruction.left], .right = values[instruction.right]},
                &values[instruction.output])) {
            known |= output;
            proven |= UINT64_C(1) << instruction_index;
        } else if ((instruction.opcode == SXML_SCALAR_COPY || instruction.opcode == SXML_SCALAR_CHECK_INTEGER ||
                    instruction.opcode == SXML_SCALAR_CHECK_BOOLEAN) && (known & left) != 0) {
            values[instruction.output] = values[instruction.left];
            known |= output;
        } else {
            known &= ~output;
        }
    }
    return proven;
}

enum { SXML_POLYNOMIAL_SAMPLE_COUNT = 4 };

typedef struct scalar_polynomial_samples {
    int64_t values[SXML_POLYNOMIAL_SAMPLE_COUNT];
    unsigned degree;
} scalar_polynomial_samples;

/* Cancel the small denominator before multiplying the factors. */
static bool choose_small(int64_t count, unsigned order, int64_t *coefficient) {
    int64_t denominator = 1;
    for (unsigned index = 2; index <= order; ++index) {
        denominator *= (int64_t)index;
    }
    int64_t product = 1;
    for (unsigned index = 0; index < order; ++index) {
        const int64_t factor = count - (int64_t)index;
        int64_t divisor = denominator;
        int64_t remainder = factor % divisor;
        while (remainder != 0) {
            const int64_t next = divisor % remainder;
            divisor = remainder;
            remainder = next;
        }
        denominator /= divisor;
        if (!sxml_integer_multiply_fits(product, factor / divisor, &product)) {
            return false;
        }
    }
    *coefficient = product;
    return true;
}

/* A polynomial is a sum of forward differences times binomial terms.
   Summing binomial(i, k) for i in [0, count) gives binomial(count, k+1). */
static bool sum_differences(scalar_polynomial_samples samples, int64_t count, int64_t *sum) {
    int64_t positive = 0;
    int64_t negative = 0;
    for (unsigned order = 0; order <= samples.degree; ++order) {
        if (samples.values[0] != 0) {
            int64_t coefficient;
            int64_t term;
            if (!choose_small(count, order + 1, &coefficient) ||
                !sxml_integer_multiply_fits(coefficient, samples.values[0], &term)) {
                return false;
            }
            /* Binomial terms grow with the prefix length. Bounds on each
               sign also prove that every ordinary partial sum fits. */
            int64_t *bound = term < 0 ? &negative : &positive;
            if (!sxml_integer_add_fits(*bound, term, bound)) {
                return false;
            }
        }
        for (unsigned sample = 0; sample < samples.degree - order; ++sample) {
            if (!sxml_integer_subtract_fits(samples.values[sample + 1], samples.values[sample],
                                            &samples.values[sample])) {
                return false;
            }
        }
    }
    *sum = positive + negative;
    return true;
}

bool sxml_scalar_sum_polynomial(const sxml_scalar_plan *plan, const sxml_scalar_range_request *request,
                                int64_t *sum) {
    int64_t distance;
    if (plan->has_branches || request->count < SXML_POLYNOMIAL_SAMPLE_COUNT ||
        request->count > INT64_MAX || request->input_modulus != 0 ||
        !sxml_integer_subtract_fits(request->last, request->first, &distance)) {
        return false;
    }
    const uint64_t safe = sxml_scalar_prove_inline_arithmetic(plan, request);
    const int64_t count = (int64_t)request->count;
    const int64_t step = distance / (count - 1);
    scalar_polynomial_samples registers[SXML_SCALAR_MAX_SLOTS];
    for (size_t register_index = 1; register_index < SXML_SCALAR_MAX_SLOTS; ++register_index) {
        if ((request->fixed_slots & (UINT32_C(1) << register_index)) != 0) {
            const int64_t literal = request->fixed_values[register_index];
            registers[register_index] = (scalar_polynomial_samples){.values = {literal, literal, literal, literal}};
        }
    }
    registers[1].degree = step == 0 ? 0 : 1;
    /* Every sampled addition stays between the checked endpoints. */
    for (unsigned sample = 0; sample < SXML_POLYNOMIAL_SAMPLE_COUNT; ++sample) {
        registers[1].values[sample] = request->first + (int64_t)sample * step;
    }
    if (request->passes_position) {
        registers[2] = (scalar_polynomial_samples){.values = {1, 2, 3, 4}, .degree = 1};
    }
    for (size_t instruction_index = 0; instruction_index < plan->instruction_count; ++instruction_index) {
        const sxml_scalar_instruction instruction = plan->instructions[instruction_index];
        scalar_polynomial_samples *output = &registers[instruction.output];
        switch ((unsigned)instruction.opcode) {
        case SXML_SCALAR_COPY:
        case SXML_SCALAR_CHECK_INTEGER:
            *output = registers[instruction.left];
            break;
        case SXML_SCALAR_ARITHMETIC: {
            const sxml_arithmetic_operator operator = (sxml_arithmetic_operator)instruction.operation;
            if ((safe & (UINT64_C(1) << instruction_index)) == 0 ||
                (operator != SXML_ARITHMETIC_OPERATOR_ADD && operator != SXML_ARITHMETIC_OPERATOR_SUBTRACT &&
                 operator != SXML_ARITHMETIC_OPERATOR_MULTIPLY)) {
                return false;
            }
            const scalar_polynomial_samples *left = &registers[instruction.left];
            const scalar_polynomial_samples *right = &registers[instruction.right];
            const unsigned degree = operator == SXML_ARITHMETIC_OPERATOR_MULTIPLY ? left->degree + right->degree :
                (left->degree > right->degree ? left->degree : right->degree);
            if (degree >= SXML_POLYNOMIAL_SAMPLE_COUNT) {
                return false;
            }
            output->degree = degree;
            for (size_t sample = 0; sample < SXML_POLYNOMIAL_SAMPLE_COUNT; ++sample) {
                if (!sxml_operator_inline_integer_value(operator,
                        (sxml_integer_operands){.left_operand = left->values[sample], .right_operand = right->values[sample]}, &output->values[sample])) {
                    return false;
                }
            }
            break;
        }
        case SXML_SCALAR_RETURN:
            return sum_differences(*output, count, sum);
        default:
            return false;
        }
    }
    return false;
}
