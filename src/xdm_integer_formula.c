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

/* The congruence multiplier * position == target modulo modulus. */
typedef struct congruence {
    int64_t multiplier;
    int64_t modulus;
    int64_t target;
} congruence;

/* The positions that solve a congruence: first, then every period. */
typedef struct congruence_solution {
    uint64_t first;
    uint64_t period;
} congruence_solution;

/* Extended Euclid finds gcd(multiplier, modulus) and the coefficient of
   multiplier. */
static bool solve_congruence(congruence equation, congruence_solution *solution) {
    const int64_t modulus = equation.modulus;
    const int64_t target = equation.target;
    int64_t remaining = modulus;
    int64_t candidate = equation.multiplier;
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
    *solution = (congruence_solution){
        .first = (uint64_t)positive_residue(coefficient * (target / remaining), reduced_modulus),
        .period = (uint64_t)reduced_modulus};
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
    congruence_solution solution;
    if (!solve_congruence((congruence){.multiplier = positive_residue(values.step, modulus),
                                       .modulus = modulus, .target = remaining}, &solution)) {
        return true;
    }
    const uint64_t phase = solution.first;
    const uint64_t period = solution.period;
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

/* count choose 2 in unsigned arithmetic. Divide the even factor before
   multiplying so the result remains correct modulo 2^64. */
static uint64_t triangular_number(uint64_t count) {
    return (count & UINT64_C(1)) != 0 ? count * ((count - 1) / 2) : (count / 2) * (count - 1);
}

typedef struct modular_run {
    uint64_t first;
    uint64_t step;
    uint64_t count;
    uint64_t modulus;
    bool negative;
} modular_run;

/* Sum floor((step*i + first) / modulus) for 0 <= i < count, modulo 2^64.
   Reduce whole quotients, then swap axes to count the same lattice
   points. The modulus decreases as in the Euclidean algorithm. The sign
   of the run plays no part. */
static uint64_t floor_sum(modular_run run) {
    uint64_t count = run.count;
    uint64_t modulus = run.modulus;
    uint64_t step = run.step;
    uint64_t first = run.first;
    uint64_t total = 0;
    for (;;) {
        total += triangular_number(count) * (step / modulus) + count * (first / modulus);
        step %= modulus;
        first %= modulus;
        /* The caller bounds count*(original modulus - 1), and neither
           count nor modulus increases after the swap. */
        const uint64_t upper = step * count + first;
        /* With no step left, upper is the reduced first, below modulus;
           the test says so before step becomes the next modulus. */
        if (step == 0 || upper < modulus) {
            return total;
        }
        count = upper / modulus;
        first = upper % modulus;
        const uint64_t divisor = modulus;
        modulus = step;
        step = divisor;
    }
}

/* Exact residues of numerator magnitudes within one sign. */
static modular_run modular_run_from(sxml_integer_progression values, int64_t modulus) {
    const int64_t first = values.first;
    const bool negative = first < 0;
    const int64_t initial = first % modulus;
    int64_t increment = values.step % modulus;
    increment = negative ? -increment : increment;
    return (modular_run){.first = (uint64_t)(negative ? -initial : initial),
        .step = (uint64_t)(increment < 0 ? increment + modulus : increment),
        .count = values.count, .modulus = (uint64_t)modulus, .negative = negative};
}

typedef struct modular_runs {
    modular_run runs[2];
    size_t count;
} modular_runs;

static bool split_modular_runs(sxml_integer_formula formula, modular_runs *runs) {
    if (formula.modulus <= 1 || formula.modulus > INT32_MAX || formula.numerator.count == 0) {
        return false;
    }
    const sxml_integer_progression values = formula.numerator;
    const uint64_t prefix = sxml_integer_progression_sign_prefix(values);
    runs->runs[0] = modular_run_from((sxml_integer_progression){.first = values.first,
        .step = values.step, .count = prefix}, formula.modulus);
    runs->count = 1;
    if (prefix < values.count) {
        runs->runs[1] = modular_run_from((sxml_integer_progression){
            .first = sxml_integer_progression_at(values, prefix), .step = values.step,
            .count = values.count - prefix}, formula.modulus);
        runs->count = 2;
    }
    return true;
}

static int64_t sum_modular_run(modular_run run) {
    const uint64_t quotient_sum = floor_sum(run);
    /* The two large terms may wrap, but their exact difference is a
       bounded, nonnegative sum of remainders. */
    const uint64_t sum = run.first * run.count + run.step * triangular_number(run.count) - run.modulus * quotient_sum;
    return run.negative ? -(int64_t)sum : (int64_t)sum;
}

bool sxml_integer_modular_sum(sxml_integer_formula formula, sxml_integer_modular_total *sum) {
    modular_runs runs;
    if (!split_modular_runs(formula, &runs)) {
        return false;
    }
    const uint64_t count = runs.runs[0].count + (runs.count == 2 ? runs.runs[1].count : 0);
    if (count > (uint64_t)INT64_MAX / (runs.runs[0].modulus - 1)) {
        return false;
    }
    sum->total = sum_modular_run(runs.runs[0]);
    if (runs.count == 2) {
        sum->total += sum_modular_run(runs.runs[1]);
    }
    sum->count = (int64_t)count;
    return true;
}

/* Which end of the values an extreme reduction asks for. */
typedef enum integer_extreme {
    SXML_INTEGER_EXTREME_SMALLEST,
    SXML_INTEGER_EXTREME_LARGEST,
} integer_extreme;

static integer_extreme opposite_extreme(integer_extreme extreme) {
    return extreme == SXML_INTEGER_EXTREME_LARGEST ? SXML_INTEGER_EXTREME_SMALLEST
                                                   : SXML_INTEGER_EXTREME_LARGEST;
}

static uint64_t modular_run_extreme(modular_run run, integer_extreme extreme) {
    const bool largest = extreme == SXML_INTEGER_EXTREME_LARGEST;
    const uint64_t period = sxml_integer_modular_period((int64_t)run.step, run.modulus);
    if (run.count >= period) {
        const uint64_t gcd = run.modulus / period;
        const uint64_t residue = run.first % gcd;
        return largest ? residue + run.modulus - gcd : residue;
    }
    /* Adding modulus - k increases a quotient when its residue is at
       least k. The difference of the floor sums counts those items. */
    const uint64_t baseline = floor_sum(run);
    uint64_t low = 0;
    uint64_t high = run.modulus;
    while (low < high) {
        const uint64_t middle = low + (high - low) / 2;
        modular_run shifted = run;
        shifted.first = run.first + run.modulus - middle;
        const uint64_t above = floor_sum(shifted) - baseline;
        if (largest ? above > 0 : above == run.count) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low - 1;
}

static bool formula_extreme(sxml_integer_formula formula, integer_extreme extreme, int64_t *best) {
    const bool largest = extreme == SXML_INTEGER_EXTREME_LARGEST;
    const sxml_integer_progression values = formula.numerator;
    if (values.count != 0 && formula.modulus == 0) {
        *best = largest == (values.step > 0)
            ? sxml_integer_progression_at(values, values.count - 1)
            : values.first;
        return true;
    }
    modular_runs runs;
    if (!split_modular_runs(formula, &runs)) {
        return false;
    }
    /* If both signs occur, the other run cannot improve the answer. */
    const size_t pick = runs.count == 2 && runs.runs[0].negative == largest ? 1 : 0;
    const modular_run run = runs.runs[pick];
    const int64_t magnitude =
        (int64_t)modular_run_extreme(run, run.negative ? opposite_extreme(extreme) : extreme);
    *best = run.negative ? -magnitude : magnitude;
    return true;
}

bool sxml_integer_formula_largest(sxml_integer_formula formula, int64_t *best) {
    return formula_extreme(formula, SXML_INTEGER_EXTREME_LARGEST, best);
}

bool sxml_integer_formula_smallest(sxml_integer_formula formula, int64_t *best) {
    return formula_extreme(formula, SXML_INTEGER_EXTREME_SMALLEST, best);
}
