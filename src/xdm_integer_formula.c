#include "xdm_internal.h"

static uint64_t unsigned_magnitude(int64_t value) {
    return value < 0 ? 0 - (uint64_t)value : (uint64_t)value;
}

uint64_t sxml_integer_modular_period(int64_t step, uint64_t modulus) {
    uint64_t gcd = modulus;
    for (uint64_t divisor = unsigned_magnitude(step) % modulus; divisor != 0;) {
        const uint64_t remainder = gcd % divisor;
        gcd = divisor;
        divisor = remainder;
    }
    return modulus / gcd;
}

uint64_t sxml_integer_progression_sign_prefix(sxml_integer_progression values) {
    if (values.count < 2) {
        return values.count;
    }
    const int64_t last = sxml_integer_progression_at(values, values.count - 1);
    if ((values.first < 0) == (last < 0)) {
        return values.count;
    }
    const uint64_t distance = unsigned_magnitude(values.first);
    const uint64_t step = unsigned_magnitude(values.step);
    return (values.first < 0 ? distance - 1 : distance) / step + 1;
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

static void find_progression_value(sxml_integer_progression values, int64_t target,
                                   sxml_index_progression *matches) {
    if (values.step == 0) {
        if (values.first == target) {
            *matches = (sxml_index_progression){.count = values.count, .stride = 1};
        }
        return;
    }
    const bool descending = values.step < 0;
    if ((descending && target > values.first) || (!descending && target < values.first)) {
        return;
    }
    const uint64_t distance = descending ? (uint64_t)values.first - (uint64_t)target
                                         : (uint64_t)target - (uint64_t)values.first;
    const uint64_t stride = unsigned_magnitude(values.step);
    if (distance % stride == 0 && distance / stride < values.count) {
        *matches = (sxml_index_progression){.start = distance / stride, .count = 1, .stride = 1};
    }
}

bool sxml_integer_formula_find(sxml_integer_formula formula, int64_t target, sxml_index_progression *matches) {
    *matches = (sxml_index_progression){0};
    const sxml_integer_progression values = formula.numerator;
    if (values.count > INT64_MAX || formula.modulus < 0 || formula.modulus > INT32_MAX) {
        return false;
    }
    if (values.count == 0) {
        return true;
    }
    if (formula.modulus == 0) {
        find_progression_value(values, target, matches);
        return true;
    }
    const int64_t modulus = formula.modulus;
    if (target <= -modulus || target >= modulus) {
        return true;
    }
    const int64_t remaining = positive_residue(target - positive_residue(values.first, modulus), modulus);
    uint64_t phase;
    uint64_t period;
    if (!solve_congruence(positive_residue(values.step, modulus), modulus, remaining, &phase, &period)) {
        return true;
    }
    uint64_t start = 0;
    uint64_t end = values.count;
    if (target != 0) {
        /* A nonzero XPath remainder also needs the dividend's sign. */
        const uint64_t prefix = sxml_integer_progression_sign_prefix(values);
        if ((target < 0) == (values.first < 0)) {
            end = prefix;
        } else {
            start = prefix;
        }
    }
    const uint64_t first = start + (phase + period - start % period) % period;
    if (first < end) {
        *matches = (sxml_index_progression){.start = first, .count = (end - 1 - first) / period + 1,
                                            .stride = period};
    }
    return true;
}
