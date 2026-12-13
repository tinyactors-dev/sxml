/*
 * Paths for the evaluator (src/evaluator_internal.h; D46, D55, D63, D75):
 * axis steps over XNodes and JNodes, node tests, document order and the
 * node set operators, and the merge sort they and SORT share.
 *
 * Golden file: src/tree_axis.c (iteration over the tree interface, no
 * recursion), after src/memory.c.
 *
 * Specification: XPath 4.0, section 4.6.3 "Path operator" (document order
 * without duplicates, XPTY0018), section 4.6.4 "Axes" (axis order, reverse
 * axes nearest first), section 4.6.5 "Node Tests" (name tests on JNodes
 * select by key), section 4.8.4 "Combining Node Sequences" (union,
 * intersect, except; XPTY0004), section 3.2.7 "Node Types"; XDM 4.0,
 * sections 6.2 (document order) and 8.5 (JNodes).
 *
 * Nothing here recurses (D71): descendants of a JNode are walked with an
 * explicit stack, sorting is bottom-up.
 */
#include "hash_internal.h"
#include "memory_internal.h"
#include "evaluator_internal.h"
#include "sort_internal.h"
#include "tree_internal.h"
#include "xdm_internal.h"

#include <math.h>
#include <stdalign.h>
#include <string.h>

/* ------------------------------------------------------------- Errors */

static const sxml_static_error sxml_step_origin_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The context item of an axis step is not a node (XPath 4.0, section "
        "4.7.4: XPTY0004, formerly XPTY0020)"),
};

static const sxml_static_error sxml_json_attribute_axis_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The attribute and namespace axes are not defined for JNodes (XPath "
        "4.0, section 4.7.5.1)"),
};

static const sxml_static_error sxml_mixed_path_result_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0018"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The result of a path operator mixes nodes and other items (XPath "
        "4.0, section 4.6.3)"),
};

static const sxml_static_error sxml_node_set_operand_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "An operand of union, intersect or except holds an item that is not a "
        "node (XPath 4.0, section 4.8.4)"),
};

/* ------------------------------------------------------------ Sorting */

sxml_status sxml_evaluator_sort_indices(sxml_allocator allocator,
                                        const sxml_index_sort_request *request) {
    const size_t index_count = request->index_count;
    if (index_count < 2) {
        return SXML_STATUS_OK;
    }
    size_t scratch_byte_count = 0;
    sxml_status status =
        sxml_size_multiply(index_count, sizeof(size_t), &scratch_byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = scratch_byte_count,
                                      .alignment = alignof(size_t)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t *source = request->indices;
    size_t *target = memory;
    /* Runs of width 1, 2, 4, ... merged pairwise; the left element wins
       ties, so the sort is stable. */
    for (size_t width = 1; status == SXML_STATUS_OK && width < index_count;
         width *= 2) {
        for (size_t run_start = 0; run_start < index_count;
             run_start += 2 * width) {
            const size_t middle = run_start + width < index_count
                                      ? run_start + width
                                      : index_count;
            const size_t run_end = middle + width < index_count
                                       ? middle + width
                                       : index_count;
            size_t left = run_start;
            size_t right = middle;
            size_t output = run_start;
            while (status == SXML_STATUS_OK && left < middle && right < run_end) {
                sxml_ordering ordering = SXML_ORDERING_EQUAL;
                status = request->compare(
                    request->compare_state,
                    (sxml_index_pair){.first_index = source[right],
                                      .second_index = source[left]},
                    &ordering);
                if (ordering == SXML_ORDERING_LESS) {
                    target[output] = source[right];
                    right += 1;
                } else {
                    target[output] = source[left];
                    left += 1;
                }
                output += 1;
            }
            while (left < middle) {
                target[output] = source[left];
                left += 1;
                output += 1;
            }
            while (right < run_end) {
                target[output] = source[right];
                right += 1;
                output += 1;
            }
        }
        size_t *swap = source;
        source = target;
        target = swap;
    }
    if (status == SXML_STATUS_OK && source != request->indices) {
        memcpy(request->indices, source, scratch_byte_count);
    }
    sxml_allocator_release(allocator, memory);
    return status;
}

static bool is_binary_float_key(sxml_item item) {
    return item.representation == SXML_ITEM_REPRESENTATION_DOUBLE ||
           item.representation == SXML_ITEM_REPRESENTATION_FLOAT;
}

/* The signed integer order of these keys is the numeric order. NaNs
   come first, and the two zeros share a key so their ties remain stable. */
static int64_t binary_float_sort_key(sxml_item item) {
    const double value = item.representation == SXML_ITEM_REPRESENTATION_DOUBLE ? item.payload.double_number
                                                                               : (double)item.payload.float_number;
    if (isnan(value)) {
        return INT64_MIN;
    }
    if (value == 0.0) {
        return 0;
    }
    uint64_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return value < 0.0 ? -1 - (int64_t)(bits & (uint64_t)INT64_MAX) : (int64_t)bits;
}

typedef struct numeric_sort_columns {
    uint64_t floating;
    uint64_t decimal;
} numeric_sort_columns;

static bool classify_numeric_sort_keys(const sxml_numeric_key_sort_request *request,
                                       numeric_sort_columns *kinds) {
    const size_t columns = request->key_count;
    for (size_t column = 0; column < columns; ++column) {
        const sxml_item first = request->keys[column].content;
        if (is_binary_float_key(first)) {
            kinds->floating |= UINT64_C(1) << column;
        } else if (sxml_atomic_item_get_decimal(first) != NULL) {
            kinds->decimal |= UINT64_C(1) << column;
        } else if (first.representation != SXML_ITEM_REPRESENTATION_INTEGER) {
            return false;
        }
    }
    if ((kinds->floating | kinds->decimal) == 0) {
        for (size_t index = columns; index < request->item_count * columns; ++index) {
            if (request->keys[index].content.representation != SXML_ITEM_REPRESENTATION_INTEGER) {
                return false;
            }
        }
    } else {
        for (size_t row_index = 1; row_index < request->item_count; ++row_index) {
            for (size_t column = 0; column < columns; ++column) {
                const sxml_item item = request->keys[row_index * columns + column].content;
                const uint64_t bit = UINT64_C(1) << column;
                if ((kinds->decimal & bit) != 0) {
                    /* Decimal key extraction checks type and scale together. */
                    continue;
                }
                const bool is_float = (kinds->floating & bit) != 0;
                if (is_float ? !is_binary_float_key(item) : item.representation != SXML_ITEM_REPRESENTATION_INTEGER) {
                    return false;
                }
            }
        }
    }
    return true;
}

sxml_status sxml_evaluator_sort_numeric_keys(sxml_dynamic_context *context,
                                            const sxml_numeric_key_sort_request *request,
                                            sxml_numeric_key_sort_outcome *outcome) {
    bool *handled = &outcome->is_sorted;
    *handled = false;
    const size_t rows = request->item_count;
    const size_t columns = request->key_count;
    uint64_t budget;
    if (rows < 64 || columns == 0 || columns > 64 ||
        !sxml_dynamic_context_plan_budget(context, &budget) || rows > budget / 18 / columns ||
        rows > SIZE_MAX / (sizeof(size_t) + sizeof(int64_t))) {
        return SXML_STATUS_OK;
    }
    numeric_sort_columns kinds = {0};
    if (!classify_numeric_sort_keys(request, &kinds)) {
        return SXML_STATUS_OK;
    }
    void *key_memory = NULL;
    void *scratch = NULL;
    sxml_status status = sxml_allocator_allocate(context->allocator,
        (sxml_allocation_request){.byte_count = rows * sizeof(int64_t), .alignment = alignof(int64_t)},
        &key_memory);
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(context->allocator,
            (sxml_allocation_request){.byte_count = rows * sizeof(size_t), .alignment = alignof(size_t)},
            &scratch);
    }
    if (status == SXML_STATUS_OK) {
        int64_t *keys = key_memory;
        /* A stable sort on each key from least to most significant gives
           lexical order and preserves ties across the entire key. */
        *handled = true;
        for (size_t remaining = columns; remaining > 0 && *handled; --remaining) {
            const size_t column = remaining - 1;
            const uint64_t bit = UINT64_C(1) << column;
            const bool is_float = (kinds.floating & bit) != 0;
            const bool is_decimal = (kinds.decimal & bit) != 0;
            int64_t minimum = INT64_MAX;
            int64_t maximum = INT64_MIN;
            for (size_t row_index = 0; row_index < rows; ++row_index) {
                const sxml_item item = request->keys[row_index * columns + column].content;
                int64_t key;
                if (is_decimal) {
                    if (!sxml_decimal_read_sort_key(sxml_atomic_item_get_decimal(item), &key)) {
                        *handled = false;
                        break;
                    }
                } else {
                    key = is_float ? binary_float_sort_key(item) : item.payload.integer;
                }
                keys[row_index] = key;
                minimum = key < minimum ? key : minimum;
                maximum = key > maximum ? key : maximum;
            }
            if (*handled) {
                const bool descending = (request->descending_columns & bit) != 0;
                sxml_sort_integer_indices(&(sxml_index_sort_span){.indices = request->indices, .scratch = scratch, .count = rows, .keys = keys}, (sxml_sort_key_range){.minimum = minimum, .maximum = maximum}, descending ? SXML_SORT_DESCENDING : SXML_SORT_ASCENDING);
            } else if (remaining != columns) {
                /* A lower-priority key already reordered the indices.
                   Restore input order before the stable fallback. */
                for (size_t row_index = 0; row_index < rows; ++row_index) {
                    request->indices[row_index] = row_index;
                }
            }
        }
        sxml_allocator_release(context->allocator, scratch);
    }
    if (key_memory != NULL) {
        sxml_allocator_release(context->allocator, key_memory);
    }
    return status;
}

/* ----------------------------------------------------------- Item lists */

/* Items a list holds before it takes allocator memory: most steps and
   document orders give a few nodes. */
#define SXML_ITEM_LIST_INLINE_COUNT 8U

/* Items collected in the list itself and then in allocator memory, each
   owned. */
typedef struct sxml_item_list {
    sxml_allocator allocator;
    /* NULL while the items fit inline_items. */
    sxml_item *items;
    size_t item_count;
    size_t item_capacity;
    sxml_item inline_items[SXML_ITEM_LIST_INLINE_COUNT];
} sxml_item_list;

static sxml_item_list sxml_item_list_start(sxml_allocator allocator) {
    return (sxml_item_list){.allocator = allocator,
                            .items = NULL,
                            .item_count = 0,
                            .item_capacity = 0};
}

/* Where the list's items are. */
static sxml_item *sxml_item_list_items(sxml_item_list *list) {
    return list->items != NULL ? list->items : list->inline_items;
}

/* Appends item, taking over the caller's reference; on failure the item
   is released. */
static sxml_status sxml_item_list_take(sxml_item_list *list, sxml_item item) {
    if (list->items == NULL && list->item_count < SXML_ITEM_LIST_INLINE_COUNT) {
        list->inline_items[list->item_count] = item;
        list->item_count += 1;
        return SXML_STATUS_OK;
    }
    if (list->items == NULL || list->item_count == list->item_capacity) {
        void *elements = list->items;
        /* Leaving the inline items: the array starts empty and they are
           copied in once it has room for one more. */
        const size_t kept_count = list->items != NULL ? list->item_count : 0;
        sxml_status status = sxml_evaluator_grow(
            list->allocator,
            &(sxml_evaluator_growth){.elements = &elements,
                                     .element_capacity = &list->item_capacity,
                                     .element_count = kept_count,
                                     .required_count = list->item_count + 1,
                                     .element_byte_count = sizeof(sxml_item),
                                     .alignment = alignof(sxml_item)});
        if (status != SXML_STATUS_OK) {
            sxml_item_release(item);
            return status;
        }
        if (list->items == NULL) {
            memcpy(elements, list->inline_items, list->item_count * sizeof(sxml_item));
        }
        list->items = elements;
    }
    list->items[list->item_count] = item;
    list->item_count += 1;
    return SXML_STATUS_OK;
}

/* Appends a retained copy of item. */
static sxml_status sxml_item_list_append(sxml_item_list *list,
                                         sxml_item item) {
    sxml_item_retain(item);
    return sxml_item_list_take(list, item);
}

static void sxml_item_list_finalize(sxml_item_list *list) {
    const sxml_item *items = sxml_item_list_items(list);
    for (size_t item_index = 0; item_index < list->item_count;
         item_index += 1) {
        sxml_item_release(items[item_index]);
    }
    if (list->items != NULL) {
        sxml_allocator_release(list->allocator, list->items);
    }
    list->items = NULL;
    list->item_count = 0;
    list->item_capacity = 0;
}

/* Makes the sequence of the list's items, owned, and empties the list:
   the sequence takes over the list's references. */
static sxml_status sxml_item_list_finish(sxml_item_list *list,
                                         sxml_item_heap *item_heap,
                                         sxml_sequence *result) {
    sxml_status status = sxml_sequence_make_vector_taking(
        item_heap,
        (sxml_item_view){.items = sxml_item_list_items(list), .item_count = list->item_count},
        result);
    if (status == SXML_STATUS_OK) {
        list->item_count = 0;
    }
    sxml_item_list_finalize(list);
    return status;
}

typedef struct sxml_node_number_list {
    uint32_t inline_numbers[16];
    uint32_t *allocated;
    size_t count;
    size_t capacity;
} sxml_node_number_list;

static const uint32_t *node_number_list_data(const sxml_node_number_list *list) {
    return list->allocated == NULL ? list->inline_numbers : list->allocated;
}

static sxml_status node_number_list_append(sxml_allocator allocator, sxml_node_number_list *list,
                                          uint32_t number) {
    if (list->allocated == NULL && list->count < sizeof(list->inline_numbers) / sizeof(uint32_t)) {
        list->inline_numbers[list->count++] = number;
        return SXML_STATUS_OK;
    }
    if (list->count >= list->capacity) {
        const bool uses_inline = list->allocated == NULL;
        void *memory = list->allocated;
        const sxml_status status = sxml_evaluator_grow(allocator,
            &(sxml_evaluator_growth){.elements = &memory, .element_capacity = &list->capacity,
                                     .element_count = uses_inline ? 0 : list->count,
                                     .required_count = list->count + 1,
                                     .element_byte_count = sizeof(uint32_t),
                                     .alignment = alignof(uint32_t)});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        list->allocated = memory;
        if (uses_inline) {
            memcpy(list->allocated, list->inline_numbers, sizeof(list->inline_numbers));
        }
    }
    list->allocated[list->count++] = number;
    return SXML_STATUS_OK;
}

static void node_number_list_finalize(sxml_allocator allocator, const sxml_node_number_list *list) {
    if (list->allocated != NULL) {
        sxml_allocator_release(allocator, list->allocated);
    }
}

/* ------------------------------------------------------------ Node tests */

/* A name and the name test it should match. */
typedef struct sxml_name_question {
    sxml_name_identifier name;
    const sxml_name_test *name_test;
} sxml_name_question;

/* Whether name matches name_test (XPath 4.0, section 4.6.5.1). */
static sxml_status sxml_name_matches_test(const sxml_item_heap *item_heap,
                                          sxml_name_question question,
                                          sxml_type_match *match);

/* A node with its description, and the node test to test it with. */
typedef struct sxml_described_node_test {
    sxml_node_reference node;
    const sxml_node_description *description;
    const sxml_node_test *node_test;
} sxml_described_node_test;

/* A node's description and the node test whose type annotation part it
   should match. */
typedef struct sxml_annotation_question {
    const sxml_node_description *description;
    const sxml_node_test *node_test;
} sxml_annotation_question;

/* element(N, T) and attribute(N, T) (XPath 4.0, section 3.2.7.2): the
   annotation is T or derived from it, and nilled elements match only with
   "?"; true for a test without a type. */
static bool sxml_annotation_matches_test(const sxml_item_heap *item_heap,
                                         sxml_annotation_question question) {
    if (question.node_test->type_annotation.index == SXML_TYPE_NONE) {
        return true;
    }
    return sxml_type_registry_is_derived_from(
               sxml_item_heap_get_type_registry(item_heap),
               (sxml_type_pair){.derived_type = question.description->type_annotation,
                                .base_type = question.node_test->type_annotation}) &&
           (!question.description->is_nilled || question.node_test->allows_nilled);
}

/* sxml_evaluator_test_node for a node already described. */
static sxml_status sxml_test_described_node(const sxml_item_heap *item_heap,
                                            const sxml_described_node_test *request,
                                            sxml_type_match *match);

sxml_status sxml_evaluator_test_node(const sxml_item_heap *item_heap,
                                     const sxml_node_test_request *request,
                                     sxml_type_match *match) {
    const sxml_arena_answer simple = sxml_arena_test_simple_node(request->node, request->node_test);
    if (simple != SXML_ARENA_ANSWER_UNDECIDED) {
        match->is_match = simple == SXML_ARENA_ANSWER_YES;
        return SXML_STATUS_OK;
    }
    sxml_node_description description;
    const sxml_status status = sxml_node_describe(request->node, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_test_described_node(
        item_heap,
        &(sxml_described_node_test){.node = request->node,
                                    .description = &description,
                                    .node_test = request->node_test},
        match);
}

static sxml_status sxml_test_described_node(const sxml_item_heap *item_heap,
                                            const sxml_described_node_test *request,
                                            sxml_type_match *match) {
    const sxml_node_test *node_test = request->node_test;
    const sxml_node_description *description = request->description;
    sxml_status status = SXML_STATUS_OK;
    bool is_match = node_test->node_kind == SXML_NODE_KIND_ANY ||
                    node_test->node_kind == description->node_kind;
    if (is_match && node_test->node_kind != SXML_NODE_KIND_ANY) {
        sxml_type_match name_match = {.is_match = false};
        status = sxml_name_matches_test(
            item_heap,
            (sxml_name_question){.name = description->node_name,
                                 .name_test = &node_test->name_test},
            &name_match);
        is_match = name_match.is_match;
    }
    if (status == SXML_STATUS_OK && is_match) {
        is_match = sxml_annotation_matches_test(
            item_heap, (sxml_annotation_question){.description = description,
                                                  .node_test = node_test});
    }
    if (status == SXML_STATUS_OK && is_match &&
        description->node_kind == SXML_NODE_KIND_DOCUMENT &&
        node_test->document_element_test.index != SXML_TYPE_NONE) {
        /* document-node(E): exactly one element child, matching E, and no
           text children (section 3.2.7.1). */
        sxml_type_description element_test;
        status = sxml_type_registry_describe_type(
            sxml_item_heap_get_type_registry(item_heap),
            node_test->document_element_test, &element_test);
        size_t element_count = 0;
        bool has_text = false;
        sxml_node_reference element = request->node;
        sxml_axis_iterator iterator;
        if (status == SXML_STATUS_OK) {
            status = sxml_axis_iterator_start(
                (sxml_axis_request){.origin = request->node,
                                    .axis = SXML_AXIS_CHILD},
                &iterator);
        }
        while (status == SXML_STATUS_OK) {
            sxml_node_iteration_step step;
            status = sxml_axis_iterator_next(&iterator, &step);
            if (status != SXML_STATUS_OK || !step.has_node) {
                break;
            }
            sxml_node_description child;
            status = sxml_node_describe(step.node, &child);
            if (status == SXML_STATUS_OK &&
                child.node_kind == SXML_NODE_KIND_ELEMENT) {
                element_count += 1;
                element = step.node;
            } else if (status == SXML_STATUS_OK &&
                       child.node_kind == SXML_NODE_KIND_TEXT) {
                has_text = true;
            }
        }
        is_match = element_count == 1 && !has_text &&
                   element_test.variety == SXML_TYPE_VARIETY_NODE_TEST;
        if (status == SXML_STATUS_OK && is_match) {
            /* The element test is one level: element(N, T) itself has no
               nested node test. */
            const sxml_node_test *inner = &element_test.variety_details.node_test;
            sxml_node_description element_description;
            status = sxml_node_describe(element, &element_description);
            if (status == SXML_STATUS_OK) {
                is_match = inner->node_kind == SXML_NODE_KIND_ANY ||
                           inner->node_kind == SXML_NODE_KIND_ELEMENT;
            }
            if (status == SXML_STATUS_OK && is_match) {
                sxml_type_match name_match = {.is_match = false};
                status = sxml_name_matches_test(
                    item_heap,
                    (sxml_name_question){.name = element_description.node_name,
                                         .name_test = &inner->name_test},
                    &name_match);
                is_match = name_match.is_match;
            }
            if (status == SXML_STATUS_OK && is_match) {
                /* document-node(element(N, T)): the element's annotation
                   too (section 3.2.7.1). */
                is_match = sxml_annotation_matches_test(
                    item_heap,
                    (sxml_annotation_question){.description = &element_description,
                                               .node_test = inner});
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        match->is_match = is_match;
    }
    return status;
}

static sxml_status sxml_name_matches_test(const sxml_item_heap *item_heap,
                                          sxml_name_question question,
                                          sxml_type_match *match) {
    const sxml_name_identifier name = question.name;
    const sxml_name_test *name_test = question.name_test;
    bool *is_match = &match->is_match;
    switch (name_test->name_test_kind) {
    case SXML_NAME_TEST_KIND_ANY_NAME:
        *is_match = true;
        return SXML_STATUS_OK;
    case SXML_NAME_TEST_KIND_EXPANDED_NAME:
        *is_match = name.index != 0 && name.index == name_test->expanded_name.index;
        return SXML_STATUS_OK;
    case SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD:
    case SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD:
        break;
    }
    if (name.index == 0) {
        *is_match = false;
        return SXML_STATUS_OK;
    }
    sxml_name_parts parts;
    sxml_status status = sxml_name_pool_get_name_parts(
        sxml_item_heap_get_name_pool(item_heap), name, &parts);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *is_match =
        name_test->name_test_kind == SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD
            ? parts.namespace_uri.index == name_test->namespace_uri.index
            : sxml_byte_view_equals(parts.local_name, name_test->local_name);
    return SXML_STATUS_OK;
}

/* --------------------------------------------------------------- Steps */

/* What a step's node test is, resolved once per step. */
typedef enum sxml_step_test_kind {
    /* node(), or jnode() without constraints: every node. */
    SXML_STEP_TEST_KIND_ANY_GENERIC_NODE,
    /* A node test of XNodes; JNodes match an element test by key. */
    SXML_STEP_TEST_KIND_NODE_TEST,
    /* Anything else (jnode(K, T), choices): the full type match. */
    SXML_STEP_TEST_KIND_TYPE_MATCH,
} sxml_step_test_kind;

typedef struct sxml_step_test {
    sxml_step_test_kind test_kind;
    /* SXML_TYPE_NODE (xnode()) matches no JNode. */
    bool matches_json_nodes;
    sxml_node_test node_test;
    /* sxml_step_request.has_qualified_name_test. */
    bool has_qualified_name_test;
    sxml_type_identifier type;
} sxml_step_test;

static sxml_status sxml_step_test_resolve(const sxml_item_heap *item_heap,
                                          sxml_type_identifier type,
                                          sxml_step_test *test) {
    *test = (sxml_step_test){.test_kind = SXML_STEP_TEST_KIND_TYPE_MATCH,
                             .matches_json_nodes = true,
                             .type = type};
    if (type.index == SXML_TYPE_GENERIC_NODE || type.index == SXML_TYPE_ITEM) {
        test->test_kind = SXML_STEP_TEST_KIND_ANY_GENERIC_NODE;
        return SXML_STATUS_OK;
    }
    sxml_type_description description;
    sxml_status status = sxml_type_registry_describe_type(
        sxml_item_heap_get_type_registry(item_heap), type, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (description.variety == SXML_TYPE_VARIETY_NODE_TEST) {
        test->test_kind = SXML_STEP_TEST_KIND_NODE_TEST;
        test->node_test = description.variety_details.node_test;
        test->matches_json_nodes = type.index != SXML_TYPE_NODE;
    } else if (description.variety == SXML_TYPE_VARIETY_JSON_NODE_TEST &&
               description.variety_details.json_node_test.key_constraint ==
                   SXML_JSON_KEY_CONSTRAINT_ANY &&
               !description.variety_details.json_node_test.has_value_type) {
        test->test_kind = SXML_STEP_TEST_KIND_ANY_GENERIC_NODE;
    }
    return SXML_STATUS_OK;
}

/* Where nodes of a step go: the dynamic context, the test and the list. */
typedef struct sxml_step_output {
    sxml_dynamic_context *dynamic_context;
    const sxml_step_test *test;
    sxml_item_list *list;
    sxml_error_record *error_record;
    /* sxml_step_request.maximum_node_count. */
    uint64_t maximum_node_count;
} sxml_step_output;

/* Appends the XNode if it matches; the item made is owned by the list.
   The node's description saves describing it again for a node test, and
   a node that does not match makes no item. */
static sxml_status sxml_step_output_add_node(const sxml_step_output *output,
                                             const sxml_described_node *node) {
    const sxml_step_test *test = output->test;
    sxml_type_match match = {.is_match = true};
    sxml_status status = SXML_STATUS_OK;
    if (test->test_kind == SXML_STEP_TEST_KIND_NODE_TEST) {
        status = sxml_test_described_node(
            output->dynamic_context->item_heap,
            &(sxml_described_node_test){.node = node->node,
                                        .description = &node->description,
                                        .node_test = &test->node_test},
            &match);
        if (status != SXML_STATUS_OK || !match.is_match) {
            return status;
        }
    }
    sxml_item item = sxml_node_item_make(node->node);
    if (test->test_kind == SXML_STEP_TEST_KIND_TYPE_MATCH) {
        status = sxml_evaluator_match_sequence_type(
            output->dynamic_context,
            &(sxml_type_match_request){
                .value = sxml_sequence_from_item(item),
                .sequence_type = {.item_type = test->type,
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .error_record = output->error_record},
            &match);
    }
    if (status != SXML_STATUS_OK || !match.is_match) {
        sxml_item_release(item);
        return status;
    }
    return sxml_item_list_take(output->list, item);
}

/* True when the JNode's key is the string text (a name test, 4.6.5). */
static sxml_status sxml_json_key_equals_text(sxml_item json_key,
                                             sxml_byte_view text,
                                             sxml_type_match *match) {
    bool *is_match = &match->is_match;
    *is_match = false;
    if (!sxml_item_is_atomic(json_key)) {
        return SXML_STATUS_OK;
    }
    const sxml_type_identifier primitive =
        sxml_atomic_item_get_primitive_type(json_key);
    if (primitive.index != SXML_TYPE_XS_STRING &&
        primitive.index != SXML_TYPE_XS_UNTYPED_ATOMIC &&
        primitive.index != SXML_TYPE_XS_ANY_URI) {
        return SXML_STATUS_OK;
    }
    sxml_atomic_datum datum;
    sxml_status status = sxml_atomic_item_get_datum(json_key, &datum);
    if (status == SXML_STATUS_OK) {
        *is_match = sxml_byte_view_equals(datum.datum_details.string.utf8, text);
    }
    return status;
}

/* A JNode and the name test of a step's element test, and whether the
   test was written as a qualified name (sxml_ir_step). */
typedef struct sxml_json_name_question {
    sxml_item json_node;
    const sxml_name_test *name_test;
    bool has_qualified_name_test;
} sxml_json_name_question;

/*
 * Whether a JNode's ·jkey· matches a name test (XPath 4.0, section
 * 4.7.5.4): * matches every JNode; an NCName a string, xs:anyURI or
 * xs:untypedAtomic key equal to it (its local name: a default element
 * namespace does not apply to keys); any other name or wildcard, Q{}a and
 * p:a among them, an xs:QName key, by the rules of XNode name tests.
 */
static sxml_status sxml_json_key_matches_name_test(const sxml_item_heap *item_heap,
                                                   sxml_json_name_question question,
                                                   sxml_type_match *match) {
    const sxml_name_test *name_test = question.name_test;
    match->is_match = false;
    if (name_test->name_test_kind == SXML_NAME_TEST_KIND_ANY_NAME) {
        match->is_match = true;
        return SXML_STATUS_OK;
    }
    sxml_json_node_description description;
    sxml_status status = sxml_json_node_describe(question.json_node, &description);
    if (status != SXML_STATUS_OK || !description.has_parent ||
        !sxml_item_is_atomic(description.json_key)) {
        return status;
    }
    if (name_test->name_test_kind == SXML_NAME_TEST_KIND_EXPANDED_NAME &&
        !question.has_qualified_name_test) {
        sxml_name_parts parts;
        status = sxml_name_pool_get_name_parts(sxml_item_heap_get_name_pool(item_heap),
                                               name_test->expanded_name, &parts);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_json_key_equals_text(description.json_key, parts.local_name, match);
    }
    if (sxml_atomic_item_get_primitive_type(description.json_key).index != SXML_TYPE_XS_QNAME) {
        return SXML_STATUS_OK;
    }
    sxml_atomic_datum datum;
    status = sxml_atomic_item_get_datum(description.json_key, &datum);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_name_matches_test(
        item_heap,
        (sxml_name_question){.name = datum.datum_details.qname.expanded_name,
                             .name_test = name_test},
        match);
}

/* Appends the JNode, taking over the caller's reference, if it matches. */
static sxml_status sxml_step_output_take_json_node(
    const sxml_step_output *output, sxml_item json_node) {
    const sxml_step_test *test = output->test;
    sxml_type_match match = {.is_match = test->matches_json_nodes};
    sxml_status status = SXML_STATUS_OK;
    if (match.is_match && test->test_kind == SXML_STEP_TEST_KIND_NODE_TEST) {
        /* A JNode matches node(), and an element test (the principal node
           kind of its axis) by its key: * any key, N the key "N" (XPath
           4.0, section 4.6.5). */
        const sxml_node_test *node_test = &test->node_test;
        if (node_test->node_kind == SXML_NODE_KIND_ELEMENT) {
            status = sxml_json_key_matches_name_test(
                output->dynamic_context->item_heap,
                (sxml_json_name_question){
                    .json_node = json_node,
                    .name_test = &node_test->name_test,
                    .has_qualified_name_test = test->has_qualified_name_test},
                &match);
        } else {
            match.is_match = node_test->node_kind == SXML_NODE_KIND_ANY;
        }
    } else if (match.is_match &&
               test->test_kind == SXML_STEP_TEST_KIND_TYPE_MATCH) {
        status = sxml_evaluator_match_sequence_type(
            output->dynamic_context,
            &(sxml_type_match_request){
                .value = sxml_sequence_from_item(json_node),
                .sequence_type = {.item_type = test->type,
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .error_record = output->error_record},
            &match);
    }
    if (status != SXML_STATUS_OK || !match.is_match) {
        sxml_item_release(json_node);
        return status;
    }
    return sxml_item_list_take(output->list, json_node);
}

static bool is_plain_node_test(const sxml_step_test *step_test, sxml_node_kind kind) {
    const sxml_node_test *test = &step_test->node_test;
    return step_test->test_kind == SXML_STEP_TEST_KIND_NODE_TEST && test->node_kind == kind &&
           test->type_annotation.index == SXML_TYPE_NONE && !test->is_schema_declaration;
}

static bool is_exact_name_test(const sxml_step_test *step_test, sxml_node_kind kind) {
    const sxml_name_test *name = &step_test->node_test.name_test;
    return is_plain_node_test(step_test, kind) && name->name_test_kind == SXML_NAME_TEST_KIND_EXPANDED_NAME &&
           name->expanded_name.index != 0;
}

static bool is_arena_step_tree(const sxml_dynamic_context *context, const sxml_tree *tree) {
    return tree->is_completed_arena && tree->name_pool == sxml_item_heap_get_name_pool(context->item_heap);
}

static bool named_descendant_step(const sxml_step_output *output, sxml_node_reference origin,
                                   sxml_axis axis) {
    return (axis == SXML_AXIS_DESCENDANT || axis == SXML_AXIS_DESCENDANT_OR_SELF) &&
           origin.namespace_number == 0 && is_arena_step_tree(output->dynamic_context, origin.tree) &&
           is_exact_name_test(output->test, SXML_NODE_KIND_ELEMENT);
}

/* Ordered roots in one arena identify disjoint or nested preorder
   intervals. A covered root contributes no new descendant in the union. */
typedef struct descendant_interval_walk {
    const sxml_step_request *request;
    sxml_name_identifier name;
    sxml_stored_node_span origins;
} descendant_interval_walk;

static sxml_status collect_descendant_intervals(sxml_dynamic_context *context,
                                                 const descendant_interval_walk *walk,
                                                 sxml_sequence *result) {
    const sxml_step_request *request = walk->request;
    const sxml_name_identifier name = walk->name;
    const sxml_stored_node_span origins = walk->origins;
    sxml_node_number_list list = {0};
    sxml_status status = SXML_STATUS_OK;
    uint32_t covered = 0;
    for (size_t index = 0; index < origins.count && status == SXML_STATUS_OK; index += 1) {
        const uint32_t root = origins.numbers[index];
        if (index != 0 && root <= covered) {
            continue;
        }
        const sxml_node_reference origin = {.tree = origins.tree, .node_index = {.index = root}};
        sxml_named_descendant_cursor cursor = sxml_arena_named_descendants_start(origin, (sxml_named_axis_step){.axis = request->axis, .name = name});
        covered = cursor.last;
        const bool only_interval = index == 0 && origins.numbers[origins.count - 1] <= covered;
        const uint64_t limit = request->maximum_node_count;
        sxml_node_number_view matches;
        if (sxml_arena_find_named_descendants(cursor, &matches)) {
            const size_t count = limit != 0 && limit < matches.count ? (size_t)limit : matches.count;
            if (only_interval) {
                return sxml_sequence_view_stored_nodes(context->item_heap,
                    (sxml_stored_node_span){.tree = origins.tree, .numbers = matches.numbers,
                        .count = count, .common_name = name, .common_kind = SXML_NODE_KIND_ELEMENT,
                        .is_document_ordered = true}, result);
            }
            for (size_t match = 0; match < count && status == SXML_STATUS_OK; match += 1) {
                status = node_number_list_append(context->allocator, &list, matches.numbers[match]);
            }
        } else {
            const uint32_t first = cursor.next;
            uint32_t number = 0;
            for (uint64_t count = 0; status == SXML_STATUS_OK && (limit == 0 || count < limit) &&
                                    sxml_arena_named_descendants_next(&cursor, &number); count += 1) {
                status = node_number_list_append(context->allocator, &list, number);
            }
            if (name.index != 0) {
                sxml_arena_record_descendant_scan(origins.tree, cursor.next - first);
            }
        }
        if (only_interval) {
            break;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_make_stored_node_vector(context->item_heap,
            (sxml_stored_node_span){.tree = origins.tree, .numbers = node_number_list_data(&list),
                                    .count = list.count, .common_name = name,
                                    .common_kind = SXML_NODE_KIND_ELEMENT, .is_document_ordered = true}, result);
    }
    node_number_list_finalize(context->allocator, &list);
    return status;
}

/* Batch an entire axis step over a single XML node or a span of stored
   nodes. Appending children of nested origins can yield an unordered
   span, which the ordinary DOCUMENT_ORDER operation will normalize. */
typedef struct stored_axis_step {
    const sxml_step_request *request;
    const sxml_step_test *test;
} stored_axis_step;

static sxml_status try_stored_axis_step(sxml_dynamic_context *context, const stored_axis_step *step,
                                       sxml_fast_path_result *outcome) {
    const sxml_step_request *request = step->request;
    const sxml_step_test *test = step->test;
    sxml_sequence *result = outcome->sequence;
    bool *handled = &outcome->is_handled;
    *handled = false;
    const sxml_axis axis = request->axis;
    const bool is_descendant = axis == SXML_AXIS_DESCENDANT || axis == SXML_AXIS_DESCENDANT_OR_SELF;
    const sxml_node_kind kind = axis == SXML_AXIS_ATTRIBUTE ? SXML_NODE_KIND_ATTRIBUTE : SXML_NODE_KIND_ELEMENT;
    const sxml_name_test *name_test = &test->node_test.name_test;
    const bool matches_any_name = name_test->name_test_kind == SXML_NAME_TEST_KIND_ANY_NAME;
    if ((axis != SXML_AXIS_CHILD && axis != SXML_AXIS_ATTRIBUTE && !is_descendant) ||
        (!is_exact_name_test(test, kind) && !(matches_any_name && is_plain_node_test(test, kind)))) {
        return SXML_STATUS_OK;
    }
    sxml_stored_node_span origins;
    sxml_node_reference singleton;
    if (sxml_item_get_node(request->origin.content, &singleton) == SXML_STATUS_OK &&
        singleton.namespace_number == 0) {
        origins = (sxml_stored_node_span){.tree = singleton.tree, .numbers = &singleton.node_index.index,
                                          .count = 1, .is_document_ordered = true};
    } else if (!sxml_sequence_read_stored_node_span(request->origin, &origins)) {
        return SXML_STATUS_OK;
    }
    if (!is_arena_step_tree(context, origins.tree)) {
        return SXML_STATUS_OK;
    }
    const sxml_name_identifier name = matches_any_name ? (sxml_name_identifier){0} : name_test->expanded_name;
    if (is_descendant) {
        /* A per-origin prefix must keep even the contained roots. */
        if (origins.count > 1 && (!origins.is_document_ordered || request->maximum_node_count != 0)) {
            return SXML_STATUS_OK;
        }
        *handled = true;
        return collect_descendant_intervals(context,
            &(descendant_interval_walk){.request = request, .name = name, .origins = origins}, result);
    }
    if (axis == SXML_AXIS_CHILD && origins.count == 1) {
        const sxml_node_reference origin = {.tree = origins.tree, .node_index = {.index = origins.numbers[0]}};
        sxml_node_number_view postings;
        uint64_t budget;
        if (sxml_dynamic_context_plan_budget(context, &budget) &&
            (context->maximum_evaluation_step_count == UINT64_MAX ||
             (uint64_t)origins.tree->node_count * 2 <= budget) &&
            sxml_arena_find_named_children(origin, name, &postings)) {
            const uint64_t limit = request->maximum_node_count;
            *handled = true;
            return sxml_sequence_view_stored_nodes(context->item_heap,
                (sxml_stored_node_span){.tree = origins.tree, .numbers = postings.numbers,
                    .count = limit != 0 && limit < postings.count ? (size_t)limit : postings.count,
                    .common_name = name, .common_kind = SXML_NODE_KIND_ELEMENT, .is_document_ordered = true},
                result);
        }
    }
    *handled = true;
    sxml_node_number_list list = {0};
    bool ordered = true;
    uint32_t previous = 0;
    const uint64_t limit = request->maximum_node_count;
    sxml_status status = SXML_STATUS_OK;
    for (size_t index = 0; index < origins.count && status == SXML_STATUS_OK; index += 1) {
        const sxml_node_reference origin = {.tree = origins.tree, .node_index = {.index = origins.numbers[index]}};
        sxml_named_axis_cursor cursor;
        sxml_arena_named_axis_start(origin, (sxml_named_axis_step){.axis = axis, .name = name}, &cursor);
        sxml_node_reference node;
        for (uint64_t count = 0; status == SXML_STATUS_OK && (limit == 0 || count < limit) &&
                                sxml_arena_named_axis_next(&cursor, &node); count += 1) {
            const uint32_t number = node.node_index.index;
            ordered = ordered && previous < number;
            previous = number;
            status = node_number_list_append(context->allocator, &list, number);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_make_stored_node_vector(context->item_heap,
            (sxml_stored_node_span){.tree = origins.tree, .numbers = node_number_list_data(&list),
                                    .count = list.count, .common_name = name,
                                    .common_kind = test->node_test.node_kind, .is_document_ordered = ordered}, result);
    }
    node_number_list_finalize(context->allocator, &list);
    return status;
}

static sxml_status append_stored_element(const sxml_step_output *output, sxml_tree *tree,
                                         uint32_t number) {
    return sxml_item_list_take(output->list, sxml_node_item_make(
        sxml_node_reference_of_stored_node((sxml_stored_node_request){.tree = tree, .node_number = number})));
}

static sxml_status named_descendant_nodes(const sxml_step_output *output, sxml_node_reference origin,
                                          sxml_axis axis) {
    const sxml_name_identifier name = output->test->node_test.name_test.expanded_name;
    sxml_named_descendant_cursor cursor =
        sxml_arena_named_descendants_start(origin, (sxml_named_axis_step){.axis = axis, .name = name});
    const uint64_t limit = output->maximum_node_count;
    sxml_node_number_view matches;
    sxml_status status = SXML_STATUS_OK;
    if (sxml_arena_find_named_descendants(cursor, &matches)) {
        const size_t count = limit != 0 && limit < matches.count ? (size_t)limit : matches.count;
        for (size_t index = 0; index < count && status == SXML_STATUS_OK; index += 1) {
            status = append_stored_element(output, origin.tree, matches.numbers[index]);
        }
        return status;
    }
    const uint32_t first = cursor.next;
    uint32_t number = 0;
    for (uint64_t count = 0; status == SXML_STATUS_OK && (limit == 0 || count < limit) &&
                            sxml_arena_named_descendants_next(&cursor, &number); count += 1) {
        status = append_stored_element(output, origin.tree, number);
    }
    sxml_arena_record_descendant_scan(origin.tree, cursor.next - first);
    return status;
}

/* One XNode axis from origin. */
static sxml_status sxml_step_xml_node(const sxml_step_output *output,
                                      sxml_node_reference origin,
                                      sxml_axis axis) {
    sxml_axis_walk walk;
    sxml_status status =
        sxml_axis_walk_start((sxml_axis_request){.origin = origin, .axis = axis}, &walk);
    /* An item demand (D259): a forward axis walks the origin's nodes in
       document order, so its first nodes are the ones read. */
    const size_t first_item = output->list->item_count;
    const bool is_forward =
        axis == SXML_AXIS_SELF || axis == SXML_AXIS_CHILD || axis == SXML_AXIS_DESCENDANT ||
        axis == SXML_AXIS_DESCENDANT_OR_SELF || axis == SXML_AXIS_ATTRIBUTE ||
        axis == SXML_AXIS_FOLLOWING_SIBLING || axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF ||
        axis == SXML_AXIS_FOLLOWING || axis == SXML_AXIS_FOLLOWING_OR_SELF;
    const uint64_t maximum_node_count = is_forward ? output->maximum_node_count : 0;
    while (status == SXML_STATUS_OK &&
           (maximum_node_count == 0 ||
            (uint64_t)(output->list->item_count - first_item) < maximum_node_count)) {
        sxml_described_node node;
        status = sxml_axis_walk_next(&walk, &node);
        if (status != SXML_STATUS_OK || !node.has_node) {
            break;
        }
        status = sxml_step_output_add_node(output, &node);
    }
    return status;
}

/* A JNode whose children are being walked, with the next child. */
typedef struct sxml_json_walk_frame {
    /* Owned. */
    sxml_item json_node;
    uint64_t next_child_index;
    uint64_t child_count;
} sxml_json_walk_frame;

/* A preorder walk of a JTree on an explicit stack. */
typedef struct sxml_json_walk {
    sxml_allocator allocator;
    sxml_item_heap *item_heap;
    sxml_json_walk_frame *frames;
    size_t frame_count;
    size_t frame_capacity;
} sxml_json_walk;

/* Pushes json_node (retained) to have its children walked. */
static sxml_status sxml_json_walk_push(sxml_json_walk *walk,
                                       sxml_item json_node) {
    sxml_json_node_description description;
    sxml_status status = sxml_json_node_describe(json_node, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (walk->frame_count == walk->frame_capacity) {
        void *elements = walk->frames;
        status = sxml_evaluator_grow(
            walk->allocator,
            &(sxml_evaluator_growth){
                .elements = &elements,
                .element_capacity = &walk->frame_capacity,
                .element_count = walk->frame_count,
                .required_count = walk->frame_count + 1,
                .element_byte_count = sizeof(sxml_json_walk_frame),
                .alignment = alignof(sxml_json_walk_frame)});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        walk->frames = elements;
    }
    sxml_item_retain(json_node);
    walk->frames[walk->frame_count] = (sxml_json_walk_frame){
        .json_node = json_node,
        .next_child_index = 0,
        .child_count = description.child_count};
    walk->frame_count += 1;
    return SXML_STATUS_OK;
}

static void sxml_json_walk_finalize(sxml_json_walk *walk) {
    for (size_t frame_index = 0; frame_index < walk->frame_count;
         frame_index += 1) {
        sxml_item_release(walk->frames[frame_index].json_node);
    }
    if (walk->frames != NULL) {
        sxml_allocator_release(walk->allocator, walk->frames);
    }
    walk->frames = NULL;
    walk->frame_count = 0;
    walk->frame_capacity = 0;
}

/* Writes the next JNode of the preorder walk, owned, to step->item, or
   sets step->has_item false at the end. */
static sxml_status sxml_json_walk_next(sxml_json_walk *walk,
                                       sxml_iteration_step *step) {
    while (walk->frame_count > 0) {
        sxml_json_walk_frame *frame = &walk->frames[walk->frame_count - 1];
        if (frame->next_child_index == frame->child_count) {
            sxml_item_release(frame->json_node);
            walk->frame_count -= 1;
            continue;
        }
        sxml_item child = {.representation = 0};
        sxml_status status = sxml_json_node_make_child(
            walk->item_heap,
            (sxml_json_child_request){.json_node = frame->json_node,
                                      .child_index = frame->next_child_index},
            &child);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        frame->next_child_index += 1;
        status = sxml_json_walk_push(walk, child);
        if (status != SXML_STATUS_OK) {
            sxml_item_release(child);
            return status;
        }
        step->item = child;
        step->has_item = true;
        return SXML_STATUS_OK;
    }
    step->has_item = false;
    return SXML_STATUS_OK;
}

/* Sends origin's descendants (preorder: document order) to output. */
static sxml_status sxml_step_json_descendants(const sxml_step_output *output,
                                              sxml_item origin) {
    sxml_json_walk walk = {.allocator = output->dynamic_context->allocator,
                           .item_heap = output->dynamic_context->item_heap,
                           .frames = NULL,
                           .frame_count = 0,
                           .frame_capacity = 0};
    sxml_status status = sxml_json_walk_push(&walk, origin);
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step walk_step = {.has_item = false,
                                         .item = {.representation = 0}};
        status = sxml_json_walk_next(&walk, &walk_step);
        if (status != SXML_STATUS_OK || !walk_step.has_item) {
            break;
        }
        const sxml_item json_node = walk_step.item;
        status = sxml_step_output_take_json_node(output, json_node);
    }
    sxml_json_walk_finalize(&walk);
    return status;
}

/* The JNodes of origin's JTree from the root in preorder up to origin
   (not included), without origin's ancestors: the preceding axis in
   document order. */
static sxml_status sxml_step_json_preceding(const sxml_step_output *output,
                                            sxml_item origin) {
    sxml_item root = origin;
    sxml_status status = SXML_STATUS_OK;
    for (;;) {
        sxml_json_node_description description;
        status = sxml_json_node_describe(root, &description);
        if (status != SXML_STATUS_OK || !description.has_parent) {
            break;
        }
        root = description.parent;
    }
    /* The walk yields the root's descendants: nothing precedes the root,
       which must not see them all. */
    if (status != SXML_STATUS_OK ||
        sxml_generic_node_is_same_node((sxml_item_pair){.first = root, .second = origin})) {
        return status;
    }
    sxml_json_walk walk = {.allocator = output->dynamic_context->allocator,
                           .item_heap = output->dynamic_context->item_heap,
                           .frames = NULL,
                           .frame_count = 0,
                           .frame_capacity = 0};
    if (status == SXML_STATUS_OK) {
        status = sxml_json_walk_push(&walk, root);
    }
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step walk_step = {.has_item = false,
                                         .item = {.representation = 0}};
        status = sxml_json_walk_next(&walk, &walk_step);
        if (status != SXML_STATUS_OK || !walk_step.has_item) {
            break;
        }
        const sxml_item json_node = walk_step.item;
        /* The walk ends at the first node not before origin: origin, or,
           for a JNode of the item axis (no child of its parent) and its
           descendants, the node after it. */
        sxml_ordering ordering = SXML_ORDERING_LESS;
        status = sxml_generic_node_compare_document_order(
            (sxml_item_pair){.first = json_node, .second = origin}, &ordering);
        if (status != SXML_STATUS_OK || ordering != SXML_ORDERING_LESS) {
            sxml_item_release(json_node);
            break;
        }
        /* Origin's ancestors come before it in document order but are not
           on the preceding axis. */
        bool is_ancestor = false;
        sxml_item probe = origin;
        while (status == SXML_STATUS_OK) {
            sxml_json_node_description description;
            status = sxml_json_node_describe(probe, &description);
            if (status != SXML_STATUS_OK || !description.has_parent) {
                break;
            }
            probe = description.parent;
            if (sxml_generic_node_is_same_node(
                    (sxml_item_pair){.first = probe, .second = json_node})) {
                is_ancestor = true;
                break;
            }
        }
        if (status != SXML_STATUS_OK || is_ancestor) {
            sxml_item_release(json_node);
            continue;
        }
        status = sxml_step_output_take_json_node(output, json_node);
    }
    sxml_json_walk_finalize(&walk);
    return status;
}

/* Reverses the items the list holds from first_index on. */
static void sxml_item_list_reverse_from(sxml_item_list *list,
                                        size_t first_index) {
    size_t low = first_index;
    size_t high = list->item_count;
    sxml_item *items = sxml_item_list_items(list);
    while (high > low + 1) {
        high -= 1;
        const sxml_item swap = items[low];
        items[low] = items[high];
        items[high] = swap;
        low += 1;
    }
}

/* Sends the children of parent from child index first to last (both
   included; last below first gives none) to output, in order. */
typedef struct sxml_json_child_range {
    sxml_item parent;
    uint64_t first_child_index;
    uint64_t end_child_index;
} sxml_json_child_range;

static sxml_status sxml_step_json_children(const sxml_step_output *output,
                                           sxml_json_child_range range) {
    sxml_status status = SXML_STATUS_OK;
    for (uint64_t child_index = range.first_child_index;
         status == SXML_STATUS_OK && child_index < range.end_child_index;
         child_index += 1) {
        sxml_item child = {.representation = 0};
        status = sxml_json_node_make_child(
            output->dynamic_context->item_heap,
            (sxml_json_child_request){.json_node = range.parent,
                                      .child_index = child_index},
            &child);
        if (status == SXML_STATUS_OK) {
            status = sxml_step_output_take_json_node(output, child);
        }
    }
    return status;
}

/* One axis from a JNode over its JTree (XPath 4.0, section 4.7.5.1; XDM
   4.0, section 8.5): the attribute and namespace axes raise XPTY0004. */
static sxml_status sxml_step_json_node(const sxml_step_output *output,
                                       sxml_item origin, sxml_axis axis) {
    sxml_json_node_description description;
    sxml_status status = sxml_json_node_describe(origin, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const size_t first_index = output->list->item_count;
    switch (axis) {
    case SXML_AXIS_SELF:
        sxml_item_retain(origin);
        return sxml_step_output_take_json_node(output, origin);
    case SXML_AXIS_CHILD:
        return sxml_step_json_children(
            output, (sxml_json_child_range){.parent = origin,
                                            .first_child_index = 0,
                                            .end_child_index =
                                                description.child_count});
    case SXML_AXIS_DESCENDANT_OR_SELF:
        sxml_item_retain(origin);
        status = sxml_step_output_take_json_node(output, origin);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_step_json_descendants(output, origin);
    case SXML_AXIS_DESCENDANT:
        return sxml_step_json_descendants(output, origin);
    case SXML_AXIS_ATTRIBUTE:
    case SXML_AXIS_NAMESPACE:
        return sxml_error_record_report(output->error_record,
                                        &sxml_json_attribute_axis_error);
    case SXML_AXIS_PARENT:
        if (!description.has_parent) {
            return SXML_STATUS_OK;
        }
        sxml_item_retain(description.parent);
        return sxml_step_output_take_json_node(output, description.parent);
    case SXML_AXIS_ANCESTOR:
    case SXML_AXIS_ANCESTOR_OR_SELF: {
        sxml_item ancestor = origin;
        bool includes = axis == SXML_AXIS_ANCESTOR_OR_SELF;
        for (;;) {
            if (includes) {
                sxml_item_retain(ancestor);
                status = sxml_step_output_take_json_node(output, ancestor);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
            }
            sxml_json_node_description ancestor_description;
            status = sxml_json_node_describe(ancestor, &ancestor_description);
            if (status != SXML_STATUS_OK || !ancestor_description.has_parent) {
                return status;
            }
            ancestor = ancestor_description.parent;
            includes = true;
        }
    }
    case SXML_AXIS_FOLLOWING_SIBLING:
    case SXML_AXIS_FOLLOWING_SIBLING_OR_SELF:
    case SXML_AXIS_PRECEDING_SIBLING:
    case SXML_AXIS_PRECEDING_SIBLING_OR_SELF: {
        sxml_json_node_description parent_description = {.has_parent = false};
        if (description.has_parent) {
            status = sxml_json_node_describe(description.parent, &parent_description);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        /* A root, and the JNode of the item axis, which is not a child of
           its parent (XPath 4.0, section 4.7.5.1; its child_index is past
           the parent's children), have no siblings. */
        if (!description.has_parent ||
            description.child_index >= parent_description.child_count) {
            if (axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF ||
                axis == SXML_AXIS_PRECEDING_SIBLING_OR_SELF) {
                sxml_item_retain(origin);
                return sxml_step_output_take_json_node(output, origin);
            }
            return SXML_STATUS_OK;
        }
        const bool includes_self = axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF ||
                                   axis == SXML_AXIS_PRECEDING_SIBLING_OR_SELF;
        const bool is_following = axis == SXML_AXIS_FOLLOWING_SIBLING ||
                                  axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF;
        const uint64_t self_index = description.child_index;
        sxml_json_child_range range = {.parent = description.parent,
                                       .first_child_index = 0,
                                       .end_child_index = 0};
        if (is_following) {
            range.first_child_index = includes_self ? self_index : self_index + 1;
            range.end_child_index = parent_description.child_count;
        } else {
            range.end_child_index = includes_self ? self_index + 1 : self_index;
        }
        status = sxml_step_json_children(output, range);
        if (status == SXML_STATUS_OK && !is_following) {
            /* Reverse axes yield nearest first. */
            sxml_item_list_reverse_from(output->list, first_index);
        }
        return status;
    }
    case SXML_AXIS_FOLLOWING:
    case SXML_AXIS_FOLLOWING_OR_SELF: {
        if (axis == SXML_AXIS_FOLLOWING_OR_SELF) {
            sxml_item_retain(origin);
            status = sxml_step_output_take_json_node(output, origin);
        }
        /* The following siblings of origin and of each ancestor, each with
           its descendants, nearest level first: document order. */
        sxml_item level = origin;
        while (status == SXML_STATUS_OK) {
            sxml_json_node_description level_description;
            status = sxml_json_node_describe(level, &level_description);
            if (status != SXML_STATUS_OK || !level_description.has_parent) {
                break;
            }
            sxml_json_node_description parent_description;
            status = sxml_json_node_describe(level_description.parent,
                                             &parent_description);
            for (uint64_t child_index = level_description.child_index + 1;
                 status == SXML_STATUS_OK &&
                 child_index < parent_description.child_count;
                 child_index += 1) {
                sxml_item sibling = {.representation = 0};
                status = sxml_json_node_make_child(
                    output->dynamic_context->item_heap,
                    (sxml_json_child_request){.json_node =
                                                  level_description.parent,
                                              .child_index = child_index},
                    &sibling);
                if (status == SXML_STATUS_OK) {
                    /* The sibling, then its descendants. */
                    sxml_item_retain(sibling);
                    status = sxml_step_output_take_json_node(output, sibling);
                    if (status == SXML_STATUS_OK) {
                        status = sxml_step_json_descendants(output, sibling);
                    }
                    sxml_item_release(sibling);
                }
            }
            level = level_description.parent;
        }
        return status;
    }
    case SXML_AXIS_PRECEDING:
    case SXML_AXIS_PRECEDING_OR_SELF:
        status = sxml_step_json_preceding(output, origin);
        if (status == SXML_STATUS_OK && axis == SXML_AXIS_PRECEDING_OR_SELF) {
            sxml_item_retain(origin);
            status = sxml_step_output_take_json_node(output, origin);
        }
        if (status == SXML_STATUS_OK) {
            sxml_item_list_reverse_from(output->list, first_index);
        }
        return status;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_byte_view *attribute_probe_slot(sxml_byte_view *table, size_t mask, sxml_byte_view value) {
    size_t index = sxml_hash_table_bytes(0, value) & mask;
    while (table[index].bytes != NULL && !sxml_byte_view_equals(table[index], value)) {
        index = (index + 1) & mask;
    }
    return &table[index];
}

static bool index_string_probes(sxml_sequence probes, sxml_byte_view *table, size_t mask) {
    sxml_sequence_iterator input = sxml_sequence_iterator_start(probes);
    for (;;) {
        sxml_iteration_step value;
        if (sxml_sequence_iterator_next(&input, NULL, &value) != SXML_STATUS_OK) {
            return false;
        }
        if (!value.has_item) {
            return true;
        }
        sxml_atomic_datum datum;
        if (!sxml_item_is_atomic(value.item) ||
            sxml_atomic_item_get_primitive_type(value.item).index != SXML_TYPE_XS_STRING ||
            sxml_atomic_item_get_datum(value.item, &datum) != SXML_STATUS_OK) {
            return false;
        }
        const sxml_byte_view text = datum.datum_details.string.utf8;
        *attribute_probe_slot(table, mask, text) = text.byte_count == 0 ? SXML_BYTE_VIEW_FROM_LITERAL("") : text;
    }
}

static bool node_number_is_before(const void *state, sxml_sort_pair pair) {
    (void)state;
    return *(const uint32_t *)pair.first < *(const uint32_t *)pair.second;
}

/* The attribute index search for every probe of a probe table. */
typedef struct attribute_index_search {
    sxml_arena_attribute_lookup lookup;
    /* The probe table: capacity slots, an empty slot has NULL bytes. */
    const sxml_byte_view *probes;
    size_t capacity;
    uint64_t budget;
} attribute_index_search;

/* What the search found and how far it got; the caller's locals. */
typedef struct attribute_index_progress {
    sxml_node_number_list *matches;
    uint64_t *examined;
    sxml_status *status;
} attribute_index_progress;

static bool index_string_matches(sxml_dynamic_context *context, const attribute_index_search *search,
                                 attribute_index_progress progress) {
    sxml_arena_attribute_lookup lookup = search->lookup;
    const sxml_byte_view *probes = search->probes;
    const size_t capacity = search->capacity;
    const uint64_t budget = search->budget;
    sxml_node_number_list *matches = progress.matches;
    uint64_t *examined = progress.examined;
    sxml_status *status = progress.status;
    bool found_index = false;
    for (size_t probe_index = 0; probe_index < capacity; ++probe_index) {
        if (probes[probe_index].bytes == NULL) {
            continue;
        }
        lookup.value = probes[probe_index];
        lookup.only_if_built = found_index;
        sxml_arena_attribute_matches candidates;
        if (!sxml_arena_tree_lookup_attribute(&lookup, &candidates)) {
            return false;
        }
        found_index = true;
        sxml_node_reference candidate;
        while (*examined < budget && sxml_arena_tree_next_attribute_match(&candidates, &candidate)) {
            *examined += 1;
            *status = node_number_list_append(context->allocator, matches, candidate.node_index.index);
            if (*status != SXML_STATUS_OK) {
                return true;
            }
        }
        if (*examined >= budget) {
            return true;
        }
    }
    /* Each element has at most one attribute of the indexed name and
       the probe table contains distinct strings. Restore document order. */
    sxml_sort_in_place(&(sxml_sort_request){
        .elements = matches->allocated == NULL ? matches->inline_numbers : matches->allocated,
        .element_count = matches->count, .element_size = sizeof(uint32_t), .is_before = node_number_is_before});
    return found_index;
}

sxml_status sxml_evaluator_match_attribute_strings(
    sxml_dynamic_context *context, const sxml_attribute_string_match *match,
    sxml_fast_path_result *result) {
    const sxml_arena_attribute_lookup *scan = match->scan;
    const sxml_sequence probes = match->probes;
    result->is_handled = false;
    uint64_t count;
    uint64_t budget;
    if (!sxml_sequence_read_stored_count(probes, &count) || count < 2 || count > 4096 ||
        !sxml_dynamic_context_plan_budget(context, &budget) || budget <= count) {
        return SXML_STATUS_OK;
    }
    size_t capacity = 8;
    while (capacity < count * 2) {
        capacity *= 2;
    }
    void *memory = NULL;
    if (sxml_allocator_allocate_array(context->allocator,
            (sxml_array_allocation_request){.element_count = capacity, .element_size = sizeof(sxml_byte_view),
                .element_alignment = alignof(sxml_byte_view)}, &memory) != SXML_STATUS_OK) {
        return SXML_STATUS_OK;
    }
    sxml_byte_view *table = memory;
    memset(table, 0, capacity * sizeof(*table));
    bool supported = index_string_probes(probes, table, capacity - 1);
    sxml_node_number_list matches = {0};
    uint64_t examined = count;
    sxml_status status = SXML_STATUS_OK;
    const bool indexed = supported && index_string_matches(context,
        &(attribute_index_search){.lookup = *scan, .probes = table, .capacity = capacity, .budget = budget},
        (attribute_index_progress){.matches = &matches, .examined = &examined, .status = &status});
    if (!indexed && supported) {
        matches.count = 0;
        examined = count;
        sxml_named_axis_cursor cursor;
        sxml_arena_named_axis_start(scan->parent, (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = scan->element_name}, &cursor);
        uint32_t hint = 0;
        sxml_stored_child_attribute key;
        while (supported && status == SXML_STATUS_OK && examined <= budget &&
               sxml_arena_next_child_attribute(&cursor, &(sxml_child_attribute_scan){.attribute = {.name = scan->attribute_name, .offset_hint = &hint}, .budget = budget, .examined = &examined}, &key)) {
            supported = key.is_untyped;
            if (supported && attribute_probe_slot(table, capacity - 1, key.text)->bytes != NULL) {
                status = node_number_list_append(context->allocator, &matches, key.row);
            }
        }
    }
    sxml_allocator_release(context->allocator, table);
    if (supported && status == SXML_STATUS_OK && examined <= budget && (!indexed || examined < budget)) {
        status = sxml_sequence_make_stored_node_vector(context->item_heap,
            (sxml_stored_node_span){.tree = scan->parent.tree, .numbers = node_number_list_data(&matches),
                .count = matches.count, .common_name = scan->element_name, .common_kind = SXML_NODE_KIND_ELEMENT,
                .is_document_ordered = true}, result->sequence);
        if (status == SXML_STATUS_OK) {
            status = sxml_dynamic_context_charge_steps(context, examined);
            result->is_handled = true;
        }
    }
    node_number_list_finalize(context->allocator, &matches);
    return status;
}

sxml_status sxml_evaluator_read_index_matches(sxml_dynamic_context *context,
                                               sxml_arena_attribute_matches *matches,
                                               sxml_sequence *result) {
    sxml_item_list list = sxml_item_list_start(context->allocator);
    sxml_node_reference node;
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && sxml_arena_tree_next_attribute_match(matches, &node)) {
        status = sxml_dynamic_context_charge_steps(context, 1);
        if (status == SXML_STATUS_OK) {
            status = sxml_item_list_take(&list, sxml_node_item_make(node));
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_item_list_finalize(&list);
        return status;
    }
    return sxml_item_list_finish(&list, context->item_heap, result);
}

/* Small paths fill a replaceable table after two observations. One large
   span per tree may instead share its immutable storage with XDM views. */
enum {
    SXML_PATH_CACHE_SLOTS = 8,
    SXML_PATH_CACHE_MAX_RESULT = 2048,
    SXML_LARGE_PATH_MAX_RESULT = 65536,
    SXML_LARGE_PATH_COUNT_SLOTS = 8,
    SXML_PATH_CACHE_MIN_VISITS = 48,
};

typedef struct sxml_cached_path {
    uint32_t origin;
    uint32_t fingerprint;
    size_t length;
    sxml_forward_path_step steps[SXML_FORWARD_PATH_MAX_STEPS];
    uint8_t step_cost[SXML_FORWARD_PATH_MAX_STEPS + 1];
    bool has_result;
    uint32_t result_count;
    uint64_t step_count;
} sxml_cached_path;

typedef struct sxml_path_cache {
    uint32_t result_capacity;
    sxml_cached_path paths[SXML_PATH_CACHE_SLOTS];
    uint32_t node_numbers[];
} sxml_path_cache;

typedef struct sxml_cached_axis_count {
    uint64_t examined;
    uint32_t count;
    sxml_axis axis;
    sxml_name_identifier name;
    bool matches_nodes;
    bool is_present;
} sxml_cached_axis_count;

/* Once published, the path's node numbers never move. XDM views hold a
   reference to the tree, where one such span may live until destruction. */
typedef struct sxml_large_path {
    sxml_cached_path path;
    size_t next_count;
    sxml_cached_axis_count counts[SXML_LARGE_PATH_COUNT_SLOTS];
    uint32_t numbers[];
} sxml_large_path;

static size_t sxml_path_cache_slot(const sxml_forward_path *path, uint32_t origin) {
    uint32_t key = path->fingerprint ^ (origin * UINT32_C(0x9e3779b9));
    key ^= key >> 16;
    key *= UINT32_C(0x85ebca6b);
    return (key ^ (key >> 16)) & (SXML_PATH_CACHE_SLOTS - 1);
}

static bool sxml_cached_path_matches(const sxml_cached_path *entry,
                                     const sxml_forward_path *path, uint32_t origin) {
    if (entry->length != path->count || entry->origin != origin ||
        entry->fingerprint != path->fingerprint ||
        memcmp(entry->step_cost, path->step_cost, sizeof(entry->step_cost)) != 0) {
        return false;
    }
    for (size_t step_index = 0; step_index < path->count; step_index += 1) {
        if (entry->steps[step_index].axis != path->steps[step_index].axis ||
            entry->steps[step_index].name.index != path->steps[step_index].name.index) {
            return false;
        }
    }
    return true;
}

static void sxml_cached_path_init(sxml_cached_path *entry, const sxml_forward_path *path,
                                  uint32_t origin) {
    *entry = (sxml_cached_path){.origin = origin, .fingerprint = path->fingerprint,
                                .length = path->count};
    memcpy(entry->steps, path->steps, path->count * sizeof(*path->steps));
    memcpy(entry->step_cost, path->step_cost, sizeof(entry->step_cost));
}

/* A path's result and the steps it cost, kept for the next run. */
typedef struct sxml_path_result_record {
    sxml_node_number_view result;
    uint64_t step_count;
} sxml_path_result_record;

static void sxml_large_path_record(sxml_node_reference root, const sxml_forward_path *path,
                                   sxml_path_result_record record) {
    const sxml_node_number_view result = record.result;
    const uint64_t step_count = record.step_count;
    if (result.count > SXML_LARGE_PATH_MAX_RESULT) {
        return;
    }
    sxml_tree *tree = root.tree;
    if (tree->optimizations[SXML_TREE_OPTIMIZATION_LARGE_PATH] != NULL) {
        return;
    }
    const size_t count = result.count;
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator, (sxml_allocation_request){
            .byte_count = sizeof(sxml_large_path) + count * sizeof(uint32_t),
            .alignment = alignof(sxml_large_path)}, &memory) != SXML_STATUS_OK) {
        return;
    }
    sxml_large_path *entry = memory;
    *entry = (sxml_large_path){0};
    sxml_cached_path_init(&entry->path, path, root.node_index.index);
    entry->path.result_count = (uint32_t)count;
    entry->path.step_count = step_count;
    memcpy(entry->numbers, result.numbers, count * sizeof(uint32_t));
    tree->optimizations[SXML_TREE_OPTIMIZATION_LARGE_PATH] = entry;
}

uint32_t sxml_evaluator_count_axis_span(const sxml_axis_span_count_request *request,
                                       uint64_t *examined) {
    sxml_large_path *entry = request->tree->optimizations[SXML_TREE_OPTIMIZATION_LARGE_PATH];
    if (entry == NULL || request->origins.numbers != entry->numbers ||
        request->origins.count != entry->path.result_count) {
        return sxml_arena_count_axis_span(request, examined);
    }
    for (size_t slot_index = 0; slot_index < SXML_LARGE_PATH_COUNT_SLOTS; slot_index += 1) {
        const sxml_cached_axis_count *count = &entry->counts[slot_index];
        if (count->is_present && count->axis == request->axis && count->name.index == request->name.index &&
            count->matches_nodes == request->matches_nodes) {
            *examined = count->examined;
            return count->count;
        }
    }
    const uint32_t count = sxml_arena_count_axis_span(request, examined);
    entry->counts[entry->next_count] = (sxml_cached_axis_count){.examined = *examined, .count = count,
        .axis = request->axis, .name = request->name, .matches_nodes = request->matches_nodes, .is_present = true};
    entry->next_count = (entry->next_count + 1) % SXML_LARGE_PATH_COUNT_SLOTS;
    return count;
}

static sxml_path_cache *sxml_path_cache_create(sxml_tree *tree) {
    const uint32_t count = sxml_tree_get_node_count(tree);
    const uint32_t capacity = count < SXML_PATH_CACHE_MAX_RESULT ? count : SXML_PATH_CACHE_MAX_RESULT;
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){
                .byte_count = sizeof(sxml_path_cache) +
                              (size_t)SXML_PATH_CACHE_SLOTS * capacity * sizeof(uint32_t),
                .alignment = alignof(sxml_path_cache)}, &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_path_cache *cache = memory;
    *cache = (sxml_path_cache){.result_capacity = capacity};
    tree->optimizations[SXML_TREE_OPTIMIZATION_PATH_CACHE] = cache;
    return cache;
}

static void sxml_path_cache_record(sxml_node_reference root, const sxml_forward_path *path,
                                   sxml_path_result_record record) {
    const sxml_node_number_view result = record.result;
    const uint64_t step_count = record.step_count;
    if (result.count > SXML_PATH_CACHE_MAX_RESULT) {
        sxml_large_path_record(root, path, record);
        return;
    }
    sxml_path_cache *cache = root.tree->optimizations[SXML_TREE_OPTIMIZATION_PATH_CACHE];
    if (cache == NULL) {
        cache = sxml_path_cache_create(root.tree);
        if (cache == NULL) {
            return;
        }
    }
    const size_t slot = sxml_path_cache_slot(path, root.node_index.index);
    sxml_cached_path *entry = &cache->paths[slot];
    if (!sxml_cached_path_matches(entry, path, root.node_index.index)) {
        sxml_cached_path_init(entry, path, root.node_index.index);
        return;
    }
    uint32_t *numbers = cache->node_numbers + slot * cache->result_capacity;
    memcpy(numbers, result.numbers, result.count * sizeof(*numbers));
    entry->result_count = (uint32_t)result.count;
    entry->step_count = step_count;
    entry->has_result = true;
}

static sxml_sequence sxml_path_reduction_result(sxml_path_reduction reduction, uint32_t matches) {
    if (reduction == SXML_PATH_REDUCTION_NONE) {
        return sxml_sequence_empty();
    }
    if (reduction == SXML_PATH_REDUCTION_COUNT) {
        return sxml_sequence_from_item(sxml_atomic_item_from_integer(matches));
    }
    const bool answer = (matches == 0) == (reduction == SXML_PATH_REDUCTION_EMPTY);
    return sxml_sequence_from_item(answer ? sxml_atomic_item_true() : sxml_atomic_item_false());
}

/* A fixed-depth stack of forward axes with a vector or scalar consumer. */
sxml_status sxml_evaluator_run_forward_path(sxml_dynamic_context *context,
                                           const sxml_forward_path_run *run,
                                           sxml_forward_path_outcome *outcome) {
    const sxml_forward_path *path = run->path;
    const sxml_node_reference root = run->root;
    sxml_sequence *result = &outcome->sequence;
    uint64_t *step_count = &outcome->step_count;
    if (path->selects_last) {
        sxml_node_reference last;
        const sxml_forward_path_step step = path->steps[0];
        *step_count = path->step_cost[0];
        *result = sxml_arena_last_named_node(root, (sxml_named_axis_step){.axis = step.axis, .name = step.name}, &last)
            ? sxml_sequence_from_item(sxml_node_item_make(last)) : sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    const sxml_forward_path_step last = path->steps[path->count - 1];
    const sxml_node_kind last_kind = last.axis == SXML_AXIS_ATTRIBUTE
                                  ? SXML_NODE_KIND_ATTRIBUTE : SXML_NODE_KIND_ELEMENT;
    const bool produces_nodes = path->reduction == SXML_PATH_REDUCTION_NONE;
    const sxml_large_path *large = produces_nodes ? root.tree->optimizations[SXML_TREE_OPTIMIZATION_LARGE_PATH] : NULL;
    if (large != NULL &&
        sxml_cached_path_matches(&large->path, path, root.node_index.index)) {
        *step_count = large->path.step_count;
        return sxml_sequence_view_stored_nodes(context->item_heap,
            (sxml_stored_node_span){.tree = root.tree, .count = large->path.result_count,
                                    .numbers = large->numbers, .common_name = last.name,
                                    .common_kind = last_kind, .is_document_ordered = true}, result);
    }
    const sxml_path_cache *cache = produces_nodes ? root.tree->optimizations[SXML_TREE_OPTIMIZATION_PATH_CACHE] : NULL;
    if (cache != NULL) {
        const size_t slot = sxml_path_cache_slot(path, root.node_index.index);
        const sxml_cached_path *entry = &cache->paths[slot];
        if (entry->has_result && sxml_cached_path_matches(entry, path, root.node_index.index)) {
            *step_count = entry->step_count;
            return sxml_sequence_make_stored_node_vector(context->item_heap,
                (sxml_stored_node_span){.tree = root.tree, .count = entry->result_count,
                                        .numbers = cache->node_numbers + slot * cache->result_capacity,
                                        .common_name = last.name, .common_kind = last_kind,
                                        .is_document_ordered = true}, result);
        }
    }
    *step_count = path->step_cost[0];
    const uint32_t *child_names = sxml_arena_tree_child_name_summary(root.tree);
    if (child_names != NULL && path->steps[0].axis == SXML_AXIS_CHILD && path->steps[0].name.index != 0 &&
        (child_names[root.node_index.index] & sxml_arena_name_summary_bit(path->steps[0].name)) == 0) {
        *result = sxml_path_reduction_result(path->reduction, 0);
        return SXML_STATUS_OK;
    }
    sxml_named_axis_cursor walks[SXML_FORWARD_PATH_MAX_STEPS];
    sxml_arena_named_axis_start(root, (sxml_named_axis_step){.axis = path->steps[0].axis, .name = path->steps[0].name}, &walks[0]);
    sxml_node_number_list list = {0};
    uint64_t examined = 0;
    size_t depth = 0;
    uint32_t matches = 0;
    const bool seeks_attribute = last.axis == SXML_AXIS_ATTRIBUTE && last.name.index != 0 && path->count > 1;
    const size_t walk_count = path->count - seeks_attribute;
    uint32_t attribute_hint = 0;
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK) {
        sxml_node_reference node;
        if (!sxml_arena_named_axis_next_counted(&walks[depth], &node, &examined)) {
            if (depth == 0) {
                break;
            }
            depth -= 1;
            continue;
        }
        *step_count += path->step_cost[depth + 1];
        if (depth + 1 == walk_count) {
            uint32_t number = node.node_index.index;
            if (seeks_attribute) {
                number = sxml_arena_find_named_attribute(node, last.name, &attribute_hint);
                examined += 1;
                if (number == UINT32_MAX) {
                    continue;
                }
                *step_count += path->step_cost[path->count];
            }
            if (produces_nodes) {
                status = node_number_list_append(context->allocator, &list, number);
            } else {
                matches += 1;
                if (path->reduction != SXML_PATH_REDUCTION_COUNT) {
                    break;
                }
            }
        } else {
            const sxml_forward_path_step next = path->steps[depth + 1];
            if (child_names != NULL && next.axis == SXML_AXIS_CHILD && next.name.index != 0 &&
                (child_names[node.node_index.index] & sxml_arena_name_summary_bit(next.name)) == 0) {
                continue;
            }
            depth += 1;
            sxml_arena_named_axis_start(node, (sxml_named_axis_step){.axis = next.axis, .name = next.name}, &walks[depth]);
        }
    }
    if (!produces_nodes) {
        *result = sxml_path_reduction_result(path->reduction, matches);
    } else if (status == SXML_STATUS_OK) {
        const uint32_t *numbers = node_number_list_data(&list);
        if (examined >= SXML_PATH_CACHE_MIN_VISITS) {
            sxml_path_cache_record(root, path, (sxml_path_result_record){
                .result = {.numbers = numbers, .count = list.count}, .step_count = *step_count});
        }
        const sxml_large_path *published = root.tree->optimizations[SXML_TREE_OPTIMIZATION_LARGE_PATH];
        const bool uses_published = large == NULL && published != NULL;
        const sxml_stored_node_span nodes = {.tree = root.tree,
            .numbers = uses_published ? published->numbers : numbers, .count = list.count,
            .common_name = last.name, .common_kind = last_kind, .is_document_ordered = true};
        status = uses_published
            ? sxml_sequence_view_stored_nodes(context->item_heap, nodes, result)
            : sxml_sequence_make_stored_node_vector(context->item_heap, nodes, result);
    }
    node_number_list_finalize(context->allocator, &list);
    return status;
}

/* True for a step whose results from several origins need sorting: every
   axis but self, child and attribute can overlap or run backwards. */
static bool sxml_axis_keeps_document_order(sxml_axis axis) {
    return axis == SXML_AXIS_SELF || axis == SXML_AXIS_CHILD ||
           axis == SXML_AXIS_ATTRIBUTE || axis == SXML_AXIS_NAMESPACE;
}

sxml_status sxml_evaluator_make_step_value(sxml_dynamic_context *dynamic_context,
                                           const sxml_step_request *request,
                                           sxml_sequence *result) {
    sxml_step_test test;
    sxml_status status =
        sxml_step_test_resolve(dynamic_context->item_heap, request->node_test, &test);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_fast_path_result stored = {.sequence = result};
    status = try_stored_axis_step(dynamic_context, &(stored_axis_step){.request = request, .test = &test}, &stored);
    if (stored.is_handled || status != SXML_STATUS_OK) {
        return status;
    }
    test.has_qualified_name_test = request->has_qualified_name_test;
    /* element() and schema-element() select no JNode (XPath 4.0, section
       4.7.5.5); * selects every one (4.7.5.4). */
    test.matches_json_nodes = test.matches_json_nodes && !request->is_xnode_type_test;
    sxml_item_list list = sxml_item_list_start(dynamic_context->allocator);
    const sxml_step_output output = {.dynamic_context = dynamic_context,
                                     .test = &test,
                                     .list = &list,
                                     .error_record = request->error_record,
                                     .maximum_node_count = request->maximum_node_count};
    sxml_sequence_iterator iterator =
        sxml_sequence_iterator_start(request->origin);
    uint64_t origin_count = 0;
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, request->error_record,
                                             &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        origin_count += 1;
        switch (sxml_item_get_kind(step.item)) {
        case SXML_ITEM_KIND_NODE: {
            sxml_node_reference node;
            status = sxml_item_get_node(step.item, &node);
            if (status == SXML_STATUS_OK && named_descendant_step(&output, node, request->axis)) {
                status = named_descendant_nodes(&output, node, request->axis);
            } else if (status == SXML_STATUS_OK) {
                status = sxml_step_xml_node(&output, node, request->axis);
            }
            break;
        }
        case SXML_ITEM_KIND_JSON_NODE:
            status = sxml_step_json_node(&output, step.item, request->axis);
            break;
        case SXML_ITEM_KIND_MAP:
        case SXML_ITEM_KIND_ARRAY: {
            /* XPath 4.0 (editor's draft of 13 October 2026), section
               4.7.5: a map or array origin is converted to a JNode as if
               by fn:jtree. */
            sxml_item root = {.representation = 0};
            status = sxml_json_node_make_root(dynamic_context->item_heap,
                                              sxml_sequence_from_item(step.item), &root);
            if (status == SXML_STATUS_OK) {
                status = sxml_step_json_node(&output, root, request->axis);
                sxml_item_release(root);
            }
            break;
        }
        case SXML_ITEM_KIND_ATOMIC:
        case SXML_ITEM_KIND_FUNCTION:
            status = sxml_error_record_report(request->error_record,
                                              &sxml_step_origin_error);
            break;
        }
    }
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_item_list_finish(&list, dynamic_context->item_heap, &value);
    } else {
        sxml_item_list_finalize(&list);
    }
    if (status == SXML_STATUS_OK && origin_count > 1 &&
        !sxml_axis_keeps_document_order(request->axis)) {
        /* Several origins (a context value of several nodes): the union of
           their steps, in document order. */
        sxml_sequence ordered = sxml_sequence_empty();
        status = sxml_evaluator_make_document_order_value(
            dynamic_context,
            &(sxml_document_order_request){.input = value,
                                           .error_record = request->error_record},
            &ordered);
        sxml_sequence_release(value);
        value = ordered;
    }
    if (status == SXML_STATUS_OK) {
        *result = value;
    }
    return status;
}

/* ------------------------------------------------------- Document order */

/* The items of a sequence, borrowed, in an array in allocator memory. */
typedef struct sxml_item_array {
    sxml_allocator allocator;
    sxml_item *items;
    size_t item_count;
} sxml_item_array;

/* Reads every item of sequence (borrowed) into a new array. */
typedef struct sxml_item_array_request {
    sxml_sequence sequence;
    sxml_error_record *error_record;
} sxml_item_array_request;

static sxml_status sxml_item_array_read(sxml_allocator allocator,
                                        sxml_item_array_request request,
                                        sxml_item_array *array) {
    const sxml_sequence sequence = request.sequence;
    sxml_error_record *error_record = request.error_record;
    *array = (sxml_item_array){.allocator = allocator, .items = NULL, .item_count = 0};
    uint64_t item_count = 0;
    sxml_status status = sxml_sequence_count(sequence, error_record, &item_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (item_count > SIZE_MAX / sizeof(sxml_item)) {
        return SXML_STATUS_ARITHMETIC_OVERFLOW;
    }
    if (item_count == 0) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = (size_t)item_count * sizeof(sxml_item),
                                  .alignment = alignof(sxml_item)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    array->items = memory;
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(sequence);
    while (array->item_count < item_count) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        array->items[array->item_count] = step.item;
        array->item_count += 1;
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, memory);
        *array = (sxml_item_array){.allocator = allocator, .items = NULL, .item_count = 0};
    }
    return status;
}

static void sxml_item_array_finalize(sxml_item_array *array) {
    if (array->items != NULL) {
        sxml_allocator_release(array->allocator, array->items);
    }
    array->items = NULL;
    array->item_count = 0;
}

/* Orders two generic nodes of an item array. */
static sxml_status sxml_compare_nodes_at(void *state, sxml_index_pair pair,
                                         sxml_ordering *ordering) {
    const sxml_item_array *array = state;
    return sxml_generic_node_compare_document_order(
        (sxml_item_pair){.first = array->items[pair.first_index],
                         .second = array->items[pair.second_index]},
        ordering);
}

/* Sorts the generic nodes of array into document order, drops duplicates
   and writes the vector, owned, to *result. */
static sxml_status sxml_make_sorted_nodes(sxml_dynamic_context *dynamic_context,
                                          sxml_item_array *array,
                                          sxml_sequence *result) {
    sxml_allocator allocator = dynamic_context->allocator;
    const size_t item_count = array->item_count;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = item_count * sizeof(size_t),
                                  .alignment = alignof(size_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t *indices = memory;
    for (size_t item_index = 0; item_index < item_count; item_index += 1) {
        indices[item_index] = item_index;
    }
    status = sxml_evaluator_sort_indices(
        allocator, &(sxml_index_sort_request){.indices = indices,
                                              .index_count = item_count,
                                              .compare = sxml_compare_nodes_at,
                                              .compare_state = array});
    sxml_item_list list = sxml_item_list_start(allocator);
    for (size_t position = 0; status == SXML_STATUS_OK && position < item_count;
         position += 1) {
        const sxml_item item = array->items[indices[position]];
        if (list.item_count > 0 &&
            sxml_generic_node_is_same_node(
                (sxml_item_pair){.first = sxml_item_list_items(&list)[list.item_count - 1],
                                 .second = item})) {
            continue;
        }
        status = sxml_item_list_append(&list, item);
    }
    sxml_allocator_release(allocator, memory);
    if (status != SXML_STATUS_OK) {
        sxml_item_list_finalize(&list);
        return status;
    }
    return sxml_item_list_finish(&list, dynamic_context->item_heap, result);
}

static bool ordered_node_concatenation(sxml_sequence sequence) {
    sxml_concatenation_view concatenation;
    if (!sxml_sequence_read_concatenation(sequence, &concatenation)) {
        return false;
    }
    sxml_stored_node_span previous = {0};
    for (size_t part_index = 0; part_index < concatenation.count; ++part_index) {
        sxml_stored_node_span current;
        if (!sxml_sequence_read_stored_node_span(concatenation.parts[part_index].sequence, &current) ||
            !current.is_document_ordered ||
            (previous.tree != NULL && (previous.tree != current.tree ||
             previous.numbers[previous.count - 1] >= current.numbers[0]))) {
            return false;
        }
        previous = current;
    }
    return true;
}

sxml_status sxml_evaluator_make_document_order_value(
    sxml_dynamic_context *dynamic_context,
    const sxml_document_order_request *request, sxml_sequence *result) {
    const sxml_sequence_representation representation =
        sxml_sequence_get_representation(request->input);
    if (representation == SXML_SEQUENCE_REPRESENTATION_EMPTY ||
        representation == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
        representation == SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE ||
        sxml_sequence_is_ordered_stored_node_view(request->input) ||
        (representation == SXML_SEQUENCE_REPRESENTATION_CONCATENATION && ordered_node_concatenation(request->input))) {
        sxml_sequence_retain(request->input);
        *result = request->input;
        return SXML_STATUS_OK;
    }
    sxml_item_array array;
    sxml_status status = sxml_item_array_read(dynamic_context->allocator, (sxml_item_array_request){.sequence = request->input, .error_record = request->error_record}, &array);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t node_count = 0;
    bool is_sorted = true;
    for (size_t item_index = 0;
         status == SXML_STATUS_OK && item_index < array.item_count;
         item_index += 1) {
        if (!sxml_item_is_generic_node(array.items[item_index])) {
            continue;
        }
        node_count += 1;
        if (item_index > 0 && is_sorted &&
            sxml_item_is_generic_node(array.items[item_index - 1])) {
            sxml_ordering ordering = SXML_ORDERING_EQUAL;
            status = sxml_generic_node_compare_document_order(
                (sxml_item_pair){.first = array.items[item_index - 1],
                                 .second = array.items[item_index]},
                &ordering);
            /* LESS: in order, and not the same node. */
            is_sorted = ordering == SXML_ORDERING_LESS;
        }
    }
    if (status == SXML_STATUS_OK && node_count != 0 &&
        node_count != array.item_count) {
        status = sxml_error_record_report(request->error_record,
                                          &sxml_mixed_path_result_error);
    }
    if (status == SXML_STATUS_OK && (node_count == 0 || is_sorted)) {
        /* No nodes, or already in order (the common case of a child step):
           the input as it is. */
        sxml_item_array_finalize(&array);
        sxml_sequence_retain(request->input);
        *result = request->input;
        return SXML_STATUS_OK;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_make_sorted_nodes(dynamic_context, &array, result);
    }
    sxml_item_array_finalize(&array);
    return status;
}

/* ------------------------------------------------------------ Node sets */

typedef struct sxml_packed_node_set {
    sxml_stored_node_span span;
    uint32_t single_number;
} sxml_packed_node_set;

static bool read_packed_node_set(sxml_sequence value, sxml_packed_node_set *operand) {
    *operand = (sxml_packed_node_set){0};
    if (sxml_sequence_read_stored_node_span(value, &operand->span)) {
        return operand->span.is_document_ordered;
    }
    if (value.content.representation == SXML_ITEM_REPRESENTATION_NONE) {
        return true;
    }
    sxml_node_reference node;
    if (value.content.representation != SXML_ITEM_REPRESENTATION_NODE ||
        sxml_item_get_node(value.content, &node) != SXML_STATUS_OK ||
        node.namespace_number != 0 || !node.tree->is_completed_arena) {
        return false;
    }
    operand->single_number = node.node_index.index;
    operand->span = (sxml_stored_node_span){.tree = node.tree, .numbers = &operand->single_number,
        .count = 1, .common_kind = SXML_NODE_KIND_ANY, .is_document_ordered = true};
    return true;
}

typedef struct sxml_packed_set_merge {
    sxml_stored_node_span left;
    sxml_stored_node_span right;
    sxml_node_set_operator operation;
} sxml_packed_set_merge;

static sxml_status append_packed_set_merge(sxml_allocator allocator, const sxml_packed_set_merge *merge,
                                           sxml_node_number_list *list) {
    const sxml_stored_node_span left = merge->left;
    const sxml_stored_node_span right = merge->right;
    const bool is_union = merge->operation == SXML_NODE_SET_OPERATOR_UNION;
    const bool is_difference = merge->operation == SXML_NODE_SET_OPERATOR_EXCEPT;
    size_t left_position = 0;
    size_t right_position = 0;
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && left_position < left.count && right_position < right.count) {
        const uint32_t left_number = left.numbers[left_position];
        const uint32_t right_number = right.numbers[right_position];
        if (left_number == right_number) {
            if (!is_difference) {
                status = node_number_list_append(allocator, list, left_number);
            }
            ++left_position;
            ++right_position;
        } else if (left_number < right_number) {
            if (is_union || is_difference) {
                status = node_number_list_append(allocator, list, left_number);
            }
            ++left_position;
        } else {
            if (is_union) {
                status = node_number_list_append(allocator, list, right_number);
            }
            ++right_position;
        }
    }
    while (status == SXML_STATUS_OK && (is_union || is_difference) && left_position < left.count) {
        status = node_number_list_append(allocator, list, left.numbers[left_position++]);
    }
    while (status == SXML_STATUS_OK && is_union && right_position < right.count) {
        status = node_number_list_append(allocator, list, right.numbers[right_position++]);
    }
    return status;
}

/* Search forward from the previous probe. Nearby numbers need a small
   interval; distant ones are found without examining the intervening nodes. */
static size_t seek_packed_node(const sxml_stored_node_span *nodes, size_t start, uint32_t target) {
    if (start == nodes->count || nodes->numbers[start] >= target) {
        return start;
    }
    const size_t length = nodes->count - start;
    size_t lower = start + 1;
    size_t distance = 1;
    while (distance < length && nodes->numbers[start + distance] < target) {
        lower = start + distance + 1;
        distance = distance >= length - distance ? length : distance * 2;
    }
    size_t upper = start + distance;
    while (lower < upper) {
        const size_t middle = lower + (upper - lower) / 2;
        if (nodes->numbers[middle] < target) {
            lower = middle + 1;
        } else {
            upper = middle;
        }
    }
    return lower;
}

static sxml_status append_packed_set_probes(sxml_allocator allocator, const sxml_packed_set_merge *merge,
                                            sxml_node_number_list *list) {
    const bool keep_matches = merge->operation == SXML_NODE_SET_OPERATOR_INTERSECT;
    const bool probe_left = !keep_matches || merge->left.count <= merge->right.count;
    const sxml_stored_node_span probes = probe_left ? merge->left : merge->right;
    const sxml_stored_node_span search = probe_left ? merge->right : merge->left;
    size_t position = 0;
    sxml_status status = SXML_STATUS_OK;
    for (size_t probe_index = 0; status == SXML_STATUS_OK && probe_index < probes.count; ++probe_index) {
        const uint32_t number = probes.numbers[probe_index];
        position = seek_packed_node(&search, position, number);
        const bool found = position < search.count && search.numbers[position] == number;
        if (found == keep_matches) {
            status = node_number_list_append(allocator, list, number);
        }
    }
    return status;
}

static sxml_status merge_packed_node_sets(sxml_dynamic_context *context, const sxml_packed_set_merge *merge,
                                          sxml_sequence *result) {
    const sxml_stored_node_span left = merge->left;
    const sxml_stored_node_span right = merge->right;
    const bool is_union = merge->operation == SXML_NODE_SET_OPERATOR_UNION;
    const bool is_intersection = merge->operation == SXML_NODE_SET_OPERATOR_INTERSECT;
    const bool use_probes = !is_union &&
        (right.count / left.count >= 8 || (is_intersection && left.count / right.count >= 8));
    sxml_node_number_list list = {0};
    sxml_status status = use_probes ? append_packed_set_probes(context->allocator, merge, &list)
                                    : append_packed_set_merge(context->allocator, merge, &list);
    if (status == SXML_STATUS_OK) {
        const sxml_name_identifier name = !is_union || left.common_name.index == right.common_name.index
            ? left.common_name : (sxml_name_identifier){0};
        const sxml_node_kind kind = !is_union || left.common_kind == right.common_kind
            ? left.common_kind : SXML_NODE_KIND_ANY;
        status = sxml_sequence_make_stored_node_vector(context->item_heap,
            (sxml_stored_node_span){.tree = left.tree, .numbers = node_number_list_data(&list),
                .count = list.count, .common_name = name, .common_kind = kind, .is_document_ordered = true}, result);
    }
    node_number_list_finalize(context->allocator, &list);
    return status;
}

typedef struct sxml_packed_set_outcome {
    bool handled;
    sxml_sequence value;
} sxml_packed_set_outcome;

enum { SXML_SHARED_NODE_SET_MAXIMUM_PARTS = 8 };

typedef struct sxml_node_set_intervals {
    sxml_sequence base;
    /* Even positions open a half-open interval. Odd positions close it. */
    uint64_t endpoints[SXML_SHARED_NODE_SET_MAXIMUM_PARTS * 2];
    size_t endpoint_count;
} sxml_node_set_intervals;

static bool read_node_set_interval(sxml_sequence sequence, sxml_node_set_intervals *set) {
    sxml_item_span slice;
    const bool is_slice = sxml_sequence_read_slice_span(sequence, &slice);
    const sxml_sequence base = is_slice ? slice.input : sequence;
    sxml_stored_node_span nodes;
    if (!sxml_sequence_read_stored_node_span(base, &nodes) || !nodes.is_document_ordered ||
        (set->endpoint_count != 0 && sxml_item_get_cell(base.content) != sxml_item_get_cell(set->base.content))) {
        return false;
    }
    const uint64_t start = is_slice ? slice.first_index : 0;
    const uint64_t end = is_slice ? slice.end_index : nodes.count;
    if (set->endpoint_count != 0) {
        const uint64_t previous_end = set->endpoints[set->endpoint_count - 1];
        if (start < previous_end) {
            return false;
        }
        if (start == previous_end) {
            set->endpoints[set->endpoint_count - 1] = end;
            return true;
        }
    }
    set->base = base;
    set->endpoints[set->endpoint_count++] = start;
    set->endpoints[set->endpoint_count++] = end;
    return true;
}

static bool read_node_set_intervals(sxml_sequence sequence, sxml_node_set_intervals *set) {
    sxml_concatenation_view concatenation;
    if (!sxml_sequence_read_concatenation(sequence, &concatenation)) {
        return read_node_set_interval(sequence, set);
    }
    if (concatenation.count > SXML_SHARED_NODE_SET_MAXIMUM_PARTS) {
        return false;
    }
    for (size_t part_index = 0; part_index < concatenation.count; ++part_index) {
        if (!read_node_set_interval(concatenation.parts[part_index].sequence, set)) {
            return false;
        }
    }
    return true;
}

typedef struct sxml_shared_node_sets {
    sxml_node_set_intervals left;
    sxml_node_set_intervals right;
    sxml_node_set_operator operation;
} sxml_shared_node_sets;

static sxml_status merge_node_set_intervals(sxml_item_heap *heap, const sxml_shared_node_sets *sets,
                                            sxml_sequence *result) {
    sxml_sequence parts[SXML_SHARED_NODE_SET_MAXIMUM_PARTS * 2];
    size_t count = 0;
    size_t left = 0;
    size_t right = 0;
    bool contains_point = false;
    uint64_t start = 0;
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && (left < sets->left.endpoint_count || right < sets->right.endpoint_count)) {
        const uint64_t left_end = left < sets->left.endpoint_count ? sets->left.endpoints[left] : UINT64_MAX;
        const uint64_t right_end = right < sets->right.endpoint_count ? sets->right.endpoints[right] : UINT64_MAX;
        const uint64_t endpoint = left_end < right_end ? left_end : right_end;
        left += left_end == endpoint;
        right += right_end == endpoint;
        const bool in_left = (left & 1) != 0;
        const bool in_right = (right & 1) != 0;
        const bool contains_next = sets->operation == SXML_NODE_SET_OPERATOR_UNION ? in_left || in_right
            : sets->operation == SXML_NODE_SET_OPERATOR_INTERSECT ? in_left && in_right : in_left && !in_right;
        if (contains_point && !contains_next) {
            status = sxml_sequence_make_slice(heap, &(sxml_item_span){.input = sets->left.base,
                .first_index = start, .has_end = true, .end_index = endpoint}, &parts[count]);
            count += status == SXML_STATUS_OK;
        } else if (!contains_point && contains_next) {
            start = endpoint;
        }
        contains_point = contains_next;
    }
    if (status == SXML_STATUS_OK && count < 2) {
        *result = count == 0 ? sxml_sequence_empty() : parts[0];
        return status;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_concatenate(heap,
            (sxml_sequence_view){.sequences = parts, .sequence_count = count}, result);
    }
    for (size_t part_index = 0; part_index < count; ++part_index) {
        sxml_sequence_release(parts[part_index]);
    }
    return status;
}

/* Both operands must share the strictly ordered vector that defines their
   node identities. Sweep the interval endpoints without reading nodes. */
static sxml_status try_shared_node_sets(sxml_item_heap *heap, const sxml_node_set_request *request,
                                       sxml_packed_set_outcome *outcome) {
    sxml_shared_node_sets sets;
    sets.left.endpoint_count = 0;
    sets.right.endpoint_count = 0;
    sets.operation = request->node_set_operator;
    if (!read_node_set_intervals(request->left_operand, &sets.left) ||
        !read_node_set_intervals(request->right_operand, &sets.right) ||
        sxml_item_get_cell(sets.left.base.content) != sxml_item_get_cell(sets.right.base.content)) {
        return SXML_STATUS_OK;
    }
    outcome->handled = true;
    return merge_node_set_intervals(heap, &sets, &outcome->value);
}

static sxml_status try_packed_node_set(sxml_dynamic_context *context, const sxml_node_set_request *request,
                                      sxml_packed_set_outcome *outcome) {
    sxml_packed_node_set left;
    sxml_packed_node_set right;
    if (!read_packed_node_set(request->left_operand, &left) ||
        !read_packed_node_set(request->right_operand, &right) ||
        (left.span.count != 0 && right.span.count != 0 && left.span.tree != right.span.tree)) {
        return SXML_STATUS_OK;
    }
    outcome->handled = true;
    const sxml_node_set_operator operation = request->node_set_operator;
    const bool same = left.span.count == right.span.count && left.span.numbers == right.span.numbers;
    if (same || left.span.count == 0 || right.span.count == 0) {
        if (operation == SXML_NODE_SET_OPERATOR_UNION) {
            outcome->value = left.span.count != 0 ? request->left_operand : request->right_operand;
        } else if ((operation == SXML_NODE_SET_OPERATOR_INTERSECT && same) ||
                   (operation == SXML_NODE_SET_OPERATOR_EXCEPT && !same && right.span.count == 0)) {
            outcome->value = request->left_operand;
        }
        sxml_sequence_retain(outcome->value);
        return SXML_STATUS_OK;
    }
    if (operation != SXML_NODE_SET_OPERATOR_UNION &&
        (left.span.numbers[left.span.count - 1] < right.span.numbers[0] ||
         right.span.numbers[right.span.count - 1] < left.span.numbers[0])) {
        if (operation == SXML_NODE_SET_OPERATOR_EXCEPT) {
            outcome->value = request->left_operand;
            sxml_sequence_retain(outcome->value);
        }
        return SXML_STATUS_OK;
    }
    sxml_packed_set_outcome shared = {0};
    sxml_status status = try_shared_node_sets(context->item_heap, request, &shared);
    if (shared.handled || status != SXML_STATUS_OK) {
        outcome->value = shared.value;
        return status;
    }
    return merge_packed_node_sets(context,
        &(sxml_packed_set_merge){.left = left.span, .right = right.span, .operation = operation},
        &outcome->value);
}

/* Reads one operand of a node set operator, sorted and without
   duplicates, as an owned sequence and its items. */
typedef struct sxml_node_set_operand {
    sxml_sequence sequence;
    sxml_item_array array;
} sxml_node_set_operand;

static sxml_status sxml_node_set_operand_read(
    sxml_dynamic_context *dynamic_context, sxml_document_order_request operand_request,
    sxml_node_set_operand *read) {
    const sxml_document_order_request *request = &operand_request;
    const sxml_sequence operand = operand_request.input;
    *read = (sxml_node_set_operand){
        .sequence = sxml_sequence_empty(),
        .array = {.allocator = dynamic_context->allocator, .items = NULL, .item_count = 0}};
    sxml_item_array raw;
    sxml_status status = sxml_item_array_read(dynamic_context->allocator, (sxml_item_array_request){.sequence = operand, .error_record = request->error_record}, &raw);
    for (size_t item_index = 0; status == SXML_STATUS_OK && item_index < raw.item_count;
         item_index += 1) {
        if (!sxml_item_is_generic_node(raw.items[item_index])) {
            status = sxml_error_record_report(request->error_record,
                                              &sxml_node_set_operand_error);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_evaluator_make_document_order_value(
            dynamic_context,
            &(sxml_document_order_request){.input = operand,
                                           .error_record = request->error_record},
            &read->sequence);
    }
    sxml_item_array_finalize(&raw);
    if (status == SXML_STATUS_OK) {
        status = sxml_item_array_read(dynamic_context->allocator, (sxml_item_array_request){.sequence = read->sequence, .error_record = request->error_record}, &read->array);
        if (status != SXML_STATUS_OK) {
            sxml_sequence_release(read->sequence);
            read->sequence = sxml_sequence_empty();
        }
    }
    return status;
}

static void sxml_node_set_operand_finalize(sxml_node_set_operand *read) {
    sxml_item_array_finalize(&read->array);
    sxml_sequence_release(read->sequence);
    read->sequence = sxml_sequence_empty();
}

sxml_status sxml_evaluator_make_node_set_value(
    sxml_dynamic_context *dynamic_context, const sxml_node_set_request *request,
    sxml_sequence *result) {
    sxml_packed_set_outcome packed = {0};
    sxml_status status = SXML_STATUS_OK;
    if (request->left_operand.content.representation == SXML_ITEM_REPRESENTATION_CONCATENATION_CELL ||
        request->right_operand.content.representation == SXML_ITEM_REPRESENTATION_CONCATENATION_CELL) {
        status = try_shared_node_sets(dynamic_context->item_heap, request, &packed);
    }
    if (status == SXML_STATUS_OK && !packed.handled) {
        status = try_packed_node_set(dynamic_context, request, &packed);
    }
    if (status != SXML_STATUS_OK || packed.handled) {
        if (status == SXML_STATUS_OK) {
            *result = packed.value;
        }
        return status;
    }
    sxml_node_set_operand left;
    status = sxml_node_set_operand_read(
        dynamic_context,
        (sxml_document_order_request){.input = request->left_operand,
                                      .error_record = request->error_record},
        &left);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_node_set_operand right;
    status = sxml_node_set_operand_read(
        dynamic_context,
        (sxml_document_order_request){.input = request->right_operand,
                                      .error_record = request->error_record},
        &right);
    if (status != SXML_STATUS_OK) {
        sxml_node_set_operand_finalize(&left);
        return status;
    }
    /* Both operands in document order: one merge walk. */
    sxml_item_list list = sxml_item_list_start(dynamic_context->allocator);
    size_t left_index = 0;
    size_t right_index = 0;
    const sxml_node_set_operator node_set_operator = request->node_set_operator;
    while (status == SXML_STATUS_OK &&
           (left_index < left.array.item_count ||
            right_index < right.array.item_count)) {
        sxml_ordering ordering = SXML_ORDERING_LESS;
        if (left_index == left.array.item_count) {
            ordering = SXML_ORDERING_GREATER;
        } else if (right_index < right.array.item_count) {
            const sxml_item_pair pair = {.first = left.array.items[left_index],
                                         .second = right.array.items[right_index]};
            if (sxml_generic_node_is_same_node(pair)) {
                ordering = SXML_ORDERING_EQUAL;
            } else {
                status = sxml_generic_node_compare_document_order(pair, &ordering);
            }
        }
        if (status != SXML_STATUS_OK) {
            break;
        }
        if (ordering == SXML_ORDERING_EQUAL) {
            if (node_set_operator != SXML_NODE_SET_OPERATOR_EXCEPT) {
                status = sxml_item_list_append(&list, left.array.items[left_index]);
            }
            left_index += 1;
            right_index += 1;
        } else if (ordering == SXML_ORDERING_LESS) {
            if (node_set_operator != SXML_NODE_SET_OPERATOR_INTERSECT) {
                status = sxml_item_list_append(&list, left.array.items[left_index]);
            }
            left_index += 1;
        } else {
            if (node_set_operator == SXML_NODE_SET_OPERATOR_UNION) {
                status =
                    sxml_item_list_append(&list, right.array.items[right_index]);
            }
            right_index += 1;
        }
    }
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_item_list_finish(&list, dynamic_context->item_heap, &value);
    } else {
        sxml_item_list_finalize(&list);
    }
    sxml_node_set_operand_finalize(&left);
    sxml_node_set_operand_finalize(&right);
    if (status == SXML_STATUS_OK) {
        *result = value;
    }
    return status;
}
