#include "evaluator_internal.h"
#include "memory_internal.h"
#include "operator_internal.h"
#include "sort_internal.h"
#include "xdm_internal.h"

#include <stdalign.h>
#include <string.h>

static bool read_integer_column(const sxml_sequence *input, sxml_atomic_vector *column) {
    if (input->content.representation == SXML_ITEM_REPRESENTATION_INTEGER) {
        *column = (sxml_atomic_vector){.packed_integers = &input->content.payload.integer, .count = 1};
        return true;
    }
    return sxml_sequence_read_atomic_vector(*input, column) && column->all_inline_integers;
}

static sxml_integer_range integer_column_bounds(sxml_atomic_vector column) {
    const int64_t first = sxml_atomic_vector_integer_at(column, 0);
    sxml_integer_range range = {.first_integer = first, .last_integer = first};
    for (size_t i = 1; i < column.count; ++i) {
        const int64_t value = sxml_atomic_vector_integer_at(column, i);
        if (value < range.first_integer) {
            range.first_integer = value;
        }
        if (value > range.last_integer) {
            range.last_integer = value;
        }
    }
    return range;
}

static bool column_contains(sxml_atomic_vector column, int64_t value) {
    for (size_t i = 0; i < column.count; ++i) {
        if (sxml_atomic_vector_integer_at(column, i) == value) {
            return true;
        }
    }
    return false;
}

static bool sorted_contains(const int64_t *sorted, size_t count, int64_t value) {
    size_t first = 0;
    size_t end = count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2;
        if (sorted[middle] < value) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return first < count && sorted[first] == value;
}

static sxml_status bitmap_intersection(sxml_dynamic_context *context, sxml_atomic_vector first,
                                       sxml_atomic_vector second, sxml_integer_range bounds,
                                       bool *matches) {
    const uint64_t base = (uint64_t)bounds.first_integer;
    const uint64_t span = (uint64_t)bounds.last_integer - base;
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate_array(context->allocator,
        (sxml_array_allocation_request){.element_count = (size_t)(span / 64) + 1,
                                        .element_size = sizeof(uint64_t), .element_alignment = alignof(uint64_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint64_t *bits = memory;
    for (size_t i = 0; i < first.count; ++i) {
        const uint64_t offset = (uint64_t)sxml_atomic_vector_integer_at(first, i) - base;
        bits[offset / 64] |= UINT64_C(1) << (offset % 64);
    }
    for (size_t i = 0; i < second.count && !*matches; ++i) {
        const uint64_t offset = (uint64_t)sxml_atomic_vector_integer_at(second, i) - base;
        *matches = offset <= span && (bits[offset / 64] & (UINT64_C(1) << (offset % 64))) != 0;
    }
    sxml_allocator_release(context->allocator, memory);
    return SXML_STATUS_OK;
}

/* Index the smaller side as in a query join. Each probe compares exact
   integers, including values beyond double's precision. */
static sxml_status integer_columns_intersect(sxml_dynamic_context *context,
                                              sxml_atomic_vector first, sxml_atomic_vector second,
                                              sxml_integer_range bounds, bool *matches) {
    *matches = false;
    if (first.count == 1) {
        *matches = column_contains(second, sxml_atomic_vector_integer_at(first, 0));
        return SXML_STATUS_OK;
    }
    const uint64_t span = (uint64_t)bounds.last_integer - (uint64_t)bounds.first_integer;
    if (span / 64 < first.count) {
        return bitmap_intersection(context, first, second, bounds, matches);
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate_array(context->allocator,
        (sxml_array_allocation_request){.element_count = first.count, .element_size = 2 * sizeof(int64_t),
                                        .element_alignment = alignof(int64_t)}, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    int64_t *keys = memory;
    if (first.packed_integers != NULL) {
        memcpy(keys, first.packed_integers, first.count * sizeof(*keys));
    } else {
        for (size_t i = 0; i < first.count; ++i) {
            keys[i] = sxml_atomic_vector_integer_at(first, i);
        }
    }
    sxml_sort_integer_radix(keys, keys + first.count, first.count, bounds.first_integer, bounds.last_integer);
    for (size_t i = 0; i < second.count && !*matches; ++i) {
        const int64_t value = sxml_atomic_vector_integer_at(second, i);
        if (value >= bounds.first_integer && value <= bounds.last_integer) {
            *matches = sorted_contains(keys, first.count, value);
        }
    }
    sxml_allocator_release(context->allocator, memory);
    return SXML_STATUS_OK;
}

/* Bounds alone decide order and inequality. Equality also checks that
   some integer belongs to both inputs, which is automatic for overlapping
   intervals that contain every integer between their bounds. */
static bool compare_integer_bounds(sxml_comparison_operator op,
                                   sxml_integer_range left, sxml_integer_range right) {
    switch (op) {
    case SXML_COMPARISON_OPERATOR_EQUAL:
        return left.first_integer <= right.last_integer && right.first_integer <= left.last_integer;
    case SXML_COMPARISON_OPERATOR_NOT_EQUAL:
        return left.first_integer != right.last_integer || left.last_integer != right.first_integer;
    case SXML_COMPARISON_OPERATOR_LESS:
        return left.first_integer < right.last_integer;
    case SXML_COMPARISON_OPERATOR_LESS_OR_EQUAL:
        return left.first_integer <= right.last_integer;
    case SXML_COMPARISON_OPERATOR_GREATER:
        return left.last_integer > right.first_integer;
    case SXML_COMPARISON_OPERATOR_GREATER_OR_EQUAL:
        return left.last_integer >= right.first_integer;
    }
    return false;
}

static sxml_status compare_integer_columns(sxml_dynamic_context *context,
                                           sxml_comparison_operator op,
                                           const sxml_sequence operands[2],
                                           bool *handled, bool *matches) {
    *handled = false;
    uint64_t budget;
    if ((operands[0].content.representation != SXML_ITEM_REPRESENTATION_VECTOR_CELL &&
         operands[1].content.representation != SXML_ITEM_REPRESENTATION_VECTOR_CELL) ||
        !sxml_dynamic_context_plan_budget(context, &budget)) {
        return SXML_STATUS_OK;
    }
    sxml_atomic_vector left;
    sxml_atomic_vector right;
    if (!read_integer_column(&operands[0], &left) || !read_integer_column(&operands[1], &right) ||
        left.count == 0 || right.count == 0) {
        return SXML_STATUS_OK;
    }
    if (op == SXML_COMPARISON_OPERATOR_EQUAL || op == SXML_COMPARISON_OPERATOR_NOT_EQUAL) {
        const bool equal = sxml_atomic_vector_integer_at(left, 0) == sxml_atomic_vector_integer_at(right, 0);
        if (equal == (op == SXML_COMPARISON_OPERATOR_EQUAL)) {
            *handled = true;
            *matches = true;
            return sxml_dynamic_context_charge_steps(context, 1);
        }
    }
    /* Eight radix passes and a bounded search per probe. Retain the
       ordinary accounting for explicitly configured evaluation budgets. */
    const uint64_t per_item = op == SXML_COMPARISON_OPERATOR_EQUAL && left.count > 1 && right.count > 1 ? 64 : 4;
    const uint64_t maximum = budget / per_item;
    if (left.count > maximum || right.count > maximum - left.count) {
        return SXML_STATUS_OK;
    }
    *handled = true;
    sxml_status status = sxml_dynamic_context_charge_steps(context, ((uint64_t)left.count + right.count) * per_item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_integer_range a = integer_column_bounds(left);
    const sxml_integer_range b = integer_column_bounds(right);
    if (op != SXML_COMPARISON_OPERATOR_EQUAL) {
        *matches = compare_integer_bounds(op, a, b);
    } else if (a.last_integer < b.first_integer || b.last_integer < a.first_integer) {
        *matches = false;
    } else if (a.first_integer == b.first_integer || a.last_integer == b.last_integer) {
        *matches = true;
    } else if (left.count <= right.count) {
        status = integer_columns_intersect(context, left, right, a, matches);
    } else {
        status = integer_columns_intersect(context, right, left, b, matches);
    }
    return status;
}

static bool compare_integer_formula(sxml_integer_formula formula,
                                    sxml_comparison_operator op,
                                    bool formula_is_left, int64_t value, bool *result) {
    if (op == SXML_COMPARISON_OPERATOR_EQUAL || op == SXML_COMPARISON_OPERATOR_NOT_EQUAL) {
        sxml_index_progression matches;
        if (!sxml_integer_formula_find(formula, value, &matches)) {
            return false;
        }
        *result = op == SXML_COMPARISON_OPERATOR_EQUAL
            ? matches.count > 0 : matches.count < formula.numerator.count;
        return true;
    }
    const bool less = op == SXML_COMPARISON_OPERATOR_LESS ||
                      op == SXML_COMPARISON_OPERATOR_LESS_OR_EQUAL;
    int64_t extreme;
    if (!sxml_integer_formula_extreme(formula, less != formula_is_left, &extreme)) {
        return false;
    }
    const int64_t left = formula_is_left ? extreme : value;
    const int64_t right = formula_is_left ? value : extreme;
    const bool inclusive = op == SXML_COMPARISON_OPERATOR_LESS_OR_EQUAL ||
                           op == SXML_COMPARISON_OPERATOR_GREATER_OR_EQUAL;
    *result = (less ? left < right : left > right) || (inclusive && left == right);
    return true;
}

/*
 * XPath 4.0, section 4.11.2: a general comparison is true when some pair
 * of items compares true. For the items first to last of a range R (in
 * either order: first is its smallest, last its largest) and an
 * integer V, R = V is first <= V <= last, R != V needs an item other than
 * V, R < V is first < V, R > V is last > V, and so on; with the range on
 * the right the order comparisons look at the other bound.
 */
static sxml_status compare_compact_integers(sxml_dynamic_context *context,
                                           sxml_comparison_operator comparison_operator,
                                           const sxml_sequence operands[2],
                                           bool *handled, bool *matches) {
    *handled = false;
    sxml_integer_formula formula;
    const bool formula_is_left = sxml_sequence_read_integer_formula(operands[0], &formula);
    if (formula_is_left || sxml_sequence_read_integer_formula(operands[1], &formula)) {
        const sxml_sequence other = operands[formula_is_left ? 1 : 0];
        if (sxml_sequence_get_representation(other) == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
            sxml_item_get_representation(other.content) == SXML_ITEM_REPRESENTATION_INTEGER) {
            *handled = compare_integer_formula(
                formula, comparison_operator, formula_is_left, other.content.payload.integer, matches);
        }
        return SXML_STATUS_OK;
    }
    sxml_integer_range bounds;
    const bool range_is_left = sxml_sequence_read_integer_range(operands[0], &bounds);
    const sxml_sequence range = operands[range_is_left ? 0 : 1];
    const sxml_sequence other = operands[range_is_left ? 1 : 0];
    if ((!range_is_left && !sxml_sequence_read_integer_range(range, &bounds)) ||
        sxml_sequence_get_representation(other) != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
        sxml_item_get_representation(other.content) != SXML_ITEM_REPRESENTATION_INTEGER) {
        return SXML_STATUS_OK;
    }
    uint64_t item_count = 0;
    const sxml_status status = sxml_sequence_count(range, context->error_record, &item_count);
    if (status != SXML_STATUS_OK || item_count == 0) {
        return status;
    }
    const int64_t value = other.content.payload.integer;
    const sxml_integer_range point = {.first_integer = value, .last_integer = value};
    *handled = true;
    *matches = range_is_left ? compare_integer_bounds(comparison_operator, bounds, point)
                             : compare_integer_bounds(comparison_operator, point, bounds);
    return SXML_STATUS_OK;
}

sxml_status sxml_evaluator_compare_integer_sequences(sxml_dynamic_context *context,
                                                     sxml_comparison_operator comparison_operator,
                                                     const sxml_sequence operands[2],
                                                     bool *handled, bool *matches) {
    const sxml_status status = compare_compact_integers(context, comparison_operator, operands, handled, matches);
    return status == SXML_STATUS_OK && !*handled
        ? compare_integer_columns(context, comparison_operator, operands, handled, matches)
        : status;
}
