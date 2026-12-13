/* Register execution for the report fragment. Only the completed output
   escapes. Unsupported data discards the buffer and resumes the IR. */
#include "register_plan_internal.h"

#include "cast_internal.h"
#include "evaluator_internal.h"
#include "hash_internal.h"
#include "memory_internal.h"
#include "operator_internal.h"

#include <stdalign.h>
#include <stdlib.h>
#include <string.h>

/* The path is borrowed from the plan. Each resume advances just far
   enough to yield another stored node or reach the end. */
void sxml_register_path_open(sxml_register_path_producer *producer, sxml_node_reference root,
                               const sxml_forward_path *path) {
    producer->depth = 0;
    producer->path = path;
    sxml_arena_named_axis_start(root, (sxml_named_axis_step){.axis = path->steps[0].axis, .name = path->steps[0].name}, &producer->levels[0]);
}

static inline bool resume_path(sxml_register_path_producer *cursor, sxml_node_reference *row,
                               uint64_t *examined) {
    const sxml_forward_path *path = cursor->path;
    for (;;) {
        sxml_named_axis_cursor *axis = &cursor->levels[cursor->depth];
        if (examined == NULL ? sxml_arena_named_axis_next(axis, row)
                             : sxml_arena_named_axis_next_counted(axis, row, examined)) {
            if (cursor->depth + 1 == path->count) {
                return true;
            }
            cursor->depth += 1;
            const sxml_forward_path_step step = path->steps[cursor->depth];
            sxml_arena_named_axis_start(*row, (sxml_named_axis_step){.axis = step.axis, .name = step.name}, &cursor->levels[cursor->depth]);
        } else if (cursor->depth == 0) {
            return false;
        } else {
            cursor->depth -= 1;
        }
    }
}

bool sxml_register_path_resume(sxml_register_path_producer *producer, sxml_node_reference *row,
                               uint64_t *examined) {
    return resume_path(producer, row, examined);
}

static bool read_stored_text(sxml_node_reference node, sxml_byte_view *text) {
    if (!sxml_arena_flat_untyped_text(node, text)) {
        return false;
    }
    if (text->byte_count == 0) {
        *text = SXML_BYTE_VIEW_FROM_LITERAL("");
    }
    return true;
}

static bool read_field(sxml_node_reference row, sxml_register_field field, sxml_byte_view *text) {
    sxml_named_axis_cursor cursor;
    if (field.child.index == 0) {
        sxml_arena_named_axis_start(row, (sxml_named_axis_step){.axis = SXML_AXIS_ATTRIBUTE, .name = field.attribute}, &cursor);
        *text = (sxml_byte_view){0};
        return !sxml_arena_named_axis_next(&cursor, &row) || read_stored_text(row, text);
    }
    sxml_arena_named_axis_start(row, (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = field.child}, &cursor);
    sxml_node_reference child;
    *text = (sxml_byte_view){0};
    if (!sxml_arena_named_axis_next(&cursor, &child)) {
        return true;
    }
    sxml_node_reference extra;
    if (sxml_arena_named_axis_next(&cursor, &extra)) {
        return false;
    }
    if (field.attribute.index != 0) {
        sxml_arena_named_axis_start(child, (sxml_named_axis_step){.axis = SXML_AXIS_ATTRIBUTE, .name = field.attribute}, &cursor);
        if (!sxml_arena_named_axis_next(&cursor, &child)) {
            return true;
        }
    }
    return read_stored_text(child, text);
}

/* Exact for unsigned decimal lexicals with a nonnegative integer on the
   right. The integer part alone decides >=. Validate every digit even
   after the comparison is decided. Other lexicals use the XDM cast. */
typedef enum decimal_test {
    SXML_DECIMAL_TEST_UNSUPPORTED,
    SXML_DECIMAL_TEST_FAILS,
    SXML_DECIMAL_TEST_PASSES,
} decimal_test;

typedef struct decimal_guard {
    sxml_byte_view text;
    uint64_t minimum;
} decimal_guard;

static decimal_test decimal_ge(decimal_guard guard) {
    const sxml_byte_view text = guard.text;
    const uint64_t minimum = guard.minimum;
    if (text.bytes == NULL) {
        /* xs:decimal(()) ge N is empty, hence false as a guard. */
        return SXML_DECIMAL_TEST_FAILS;
    }
    if (text.byte_count > 18) {
        return SXML_DECIMAL_TEST_UNSUPPORTED;
    }
    size_t offset = 0;
    uint64_t integer = 0;
    while (offset < text.byte_count && text.bytes[offset] >= '0' && text.bytes[offset] <= '9') {
        const uint64_t digit = (uint64_t)(text.bytes[offset] - '0');
        if (integer < minimum) {
            integer = integer * 10 + digit;
        }
        offset += 1;
    }
    if (offset == 0) {
        return SXML_DECIMAL_TEST_UNSUPPORTED;
    }
    if (offset < text.byte_count && text.bytes[offset] == '.') {
        offset += 1;
        while (offset < text.byte_count && text.bytes[offset] >= '0' && text.bytes[offset] <= '9') {
            offset += 1;
        }
    }
    if (offset != text.byte_count) {
        return SXML_DECIMAL_TEST_UNSUPPORTED;
    }
    return integer >= minimum ? SXML_DECIMAL_TEST_PASSES : SXML_DECIMAL_TEST_FAILS;
}

/* Use the ordinary cast and value comparison outside the inline lexical
   range. A failure declines this private region, so the semantic evaluator
   raises the original error with its source location. */
static decimal_test general_decimal_ge(sxml_item_heap *heap, decimal_guard guard) {
    sxml_string string;
    if (sxml_string_from_utf8(guard.text, &string) != SXML_STATUS_OK) {
        return SXML_DECIMAL_TEST_UNSUPPORTED;
    }
    sxml_item lexical;
    if (sxml_atomic_item_make(heap,
            &(sxml_atomic_item_request){.type = sxml_builtin_type_identifier(SXML_TYPE_XS_UNTYPED_ATOMIC),
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING, .datum_details.string = string}},
            &lexical) != SXML_STATUS_OK) {
        return SXML_DECIMAL_TEST_UNSUPPORTED;
    }
    sxml_item decimal;
    sxml_status status = sxml_operator_cast_item(heap,
        &(sxml_operator_cast){.item = lexical, .target_type = SXML_TYPE_XS_DECIMAL}, &decimal);
    sxml_item_release(lexical);
    if (status != SXML_STATUS_OK) {
        return SXML_DECIMAL_TEST_UNSUPPORTED;
    }
    sxml_sequence comparison = sxml_sequence_empty();
    status = sxml_operator_make_value_comparison(heap,
        &(sxml_comparison_request){.comparison_operator = SXML_COMPARISON_OPERATOR_GREATER_OR_EQUAL,
            .left_operand = sxml_sequence_from_item(decimal),
            .right_operand = sxml_sequence_from_item(sxml_atomic_item_from_integer((int64_t)guard.minimum))},
        &comparison);
    sxml_item_release(decimal);
    decimal_test test = SXML_DECIMAL_TEST_UNSUPPORTED;
    if (status == SXML_STATUS_OK) {
        sxml_atomic_datum datum;
        if (sxml_atomic_item_get_datum(comparison.content, &datum) == SXML_STATUS_OK) {
            test = datum.datum_details.boolean ? SXML_DECIMAL_TEST_PASSES : SXML_DECIMAL_TEST_FAILS;
        }
    }
    sxml_sequence_release(comparison);
    return test;
}

/* Writes the row's parts; the caller writes the separator between rows. */
static sxml_status append_row(sxml_output_stream stream, const sxml_register_plan *plan,
                              const sxml_byte_view *text) {
    sxml_status status = SXML_STATUS_OK;
    for (uint8_t part_index = 0; status == SXML_STATUS_OK && part_index < plan->part_count; ++part_index) {
        const sxml_register_part part = plan->parts[part_index];
        const sxml_byte_view value = part.reads_register ? text[part.text_register] : part.literal;
        if (value.byte_count != 0) {
            status = sxml_output_stream_write(stream, value);
        }
    }
    return status;
}

static sxml_status finish_text(sxml_item_heap *heap, sxml_byte_view text, sxml_sequence *result) {
    sxml_string string;
    sxml_status status = sxml_string_from_utf8(text, &string);
    if (status == SXML_STATUS_OK) {
        sxml_item item;
        status = sxml_atomic_item_make(heap,
            &(sxml_atomic_item_request){.type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING, .datum_details.string = string}},
            &item);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(item);
        }
    }
    return status;
}

typedef struct {
    sxml_byte_view key;
    uint64_t count;
    uint64_t last_row;
    size_t code;
} key_count;

enum { SXML_REGISTER_INLINE_KEYS = 8 };

typedef struct {
    /* Grows the slots once the inline table fills, and sorts them. */
    sxml_allocator allocator;
    key_count *slots;
    size_t capacity;
    size_t load;
    key_count **ordered;
    size_t position;
    bool owns_slots;
} count_table;

static key_count *lookup(count_table table, sxml_byte_view key) {
    if (!table.owns_slots) {
        size_t slot = 0;
        while (table.slots[slot].key.bytes != NULL &&
               !sxml_byte_view_equals(table.slots[slot].key, key)) {
            ++slot;
        }
        return &table.slots[slot];
    }
    const size_t mask = table.capacity - 1;
    size_t slot = sxml_hash_table_bytes(0, key) & mask;
    while (table.slots[slot].key.bytes != NULL &&
           !sxml_byte_view_equals(table.slots[slot].key, key)) {
        slot = (slot + 1) & mask;
    }
    return &table.slots[slot];
}

static sxml_status expand_counts(count_table *table) {
    const sxml_allocator allocator = table->allocator;
    const size_t capacity = table->capacity == 0 ? 32 : table->capacity * 2;
    if (capacity <= table->capacity) {
        return SXML_STATUS_ARITHMETIC_OVERFLOW;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate_array(allocator,
        (sxml_array_allocation_request){.element_count = capacity, .element_size = sizeof(key_count),
            .element_alignment = alignof(key_count)}, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memset(memory, 0, capacity * sizeof(key_count));
    count_table grown = {.allocator = allocator, .slots = memory, .capacity = capacity, .load = table->load,
                         .owns_slots = true};
    for (size_t slot_index = 0; slot_index < table->capacity; ++slot_index) {
        const key_count entry = table->slots[slot_index];
        if (entry.key.bytes != NULL) {
            *lookup(grown, entry.key) = entry;
        }
    }
    if (table->owns_slots) {
        sxml_allocator_release(allocator, table->slots);
    }
    *table = grown;
    return SXML_STATUS_OK;
}

/* Counts the key once for the row with the given ordinal. */
static sxml_status count_key(count_table *table, sxml_byte_view key, uint64_t ordinal) {
    if (key.bytes == NULL) {
        key = SXML_BYTE_VIEW_FROM_LITERAL("");
    }
    key_count *entry = lookup(*table, key);
    if (entry->key.bytes == NULL) {
        if (table->load >= table->capacity / 2) {
            const sxml_status status = expand_counts(table);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            entry = lookup(*table, key);
        }
        entry->key = key;
        entry->code = table->load++;
    }
    if (entry->last_row != ordinal) {
        entry->last_row = ordinal;
        ++entry->count;
    }
    return SXML_STATUS_OK;
}

typedef struct {
    sxml_register_path_producer path;
    sxml_node_reference prefix[SXML_REGISTER_INLINE_KEYS / 2 + 1];
    size_t count;
    size_t position;
} join_probe;

/* The two sides of a join: the plan's path from root yields the probe
   rows, and the input rows carry the attributes that are counted. */
typedef struct join_sides {
    const sxml_register_plan *plan;
    sxml_node_reference root;
    sxml_sequence input;
    uint64_t input_count;
} join_sides;

/* Counting join keys: the table, the probe rows read so far, the steps
   charged, and whether the data stayed within what the register plan
   can read. */
typedef struct join_counter {
    count_table *table;
    join_probe *probe;
    sxml_register_field group_key;
    uint64_t steps;
    /* Count only the keys the probe already put in the table. */
    bool matches_only;
    bool is_supported;
} join_counter;

static sxml_status count_attributes(join_counter *counter, sxml_node_reference row, uint64_t ordinal) {
    const sxml_register_field field = counter->group_key;
    sxml_named_axis_cursor children;
    sxml_arena_named_axis_start(row, (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = field.child}, &children);
    sxml_node_reference child;
    while (sxml_arena_named_axis_next(&children, &child)) {
        sxml_named_axis_cursor attributes;
        sxml_arena_named_axis_start(child, (sxml_named_axis_step){.axis = SXML_AXIS_ATTRIBUTE, .name = field.attribute}, &attributes);
        sxml_node_reference attribute;
        if (sxml_arena_named_axis_next(&attributes, &attribute)) {
            sxml_byte_view key;
            if (!sxml_arena_flat_untyped_text(attribute, &key)) {
                counter->is_supported = false;
                break;
            }
            if (counter->matches_only) {
                key_count *entry = lookup(*counter->table, key);
                if (entry->key.bytes != NULL && entry->last_row != ordinal) {
                    entry->last_row = ordinal;
                    ++entry->count;
                }
            } else {
                const sxml_status status = count_key(counter->table, key, ordinal);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
            }
        }
    }
    return SXML_STATUS_OK;
}

/* A full query-time index stores every distinct key. A small probe
   input only needs counters for the keys that the query will read. */
static sxml_status build_join_counts(const join_sides *sides, join_counter *counter) {
    const sxml_register_plan *plan = sides->plan;
    join_probe *probe = counter->probe;
    sxml_register_path_open(&probe->path, sides->root, &plan->path);
    /* Reserve the sampling work for cases where each sampled row could
       save several index entries. One more row ends the bounded sample. */
    const uint64_t threshold = sides->input_count / 8;
    const size_t limit = threshold < SXML_REGISTER_INLINE_KEYS / 2 ? (size_t)threshold
                                                                   : SXML_REGISTER_INLINE_KEYS / 2;
    counter->matches_only = false;
    if (limit != 0) {
        while (probe->count <= limit) {
            ++counter->steps;
            if (!resume_path(&probe->path, &probe->prefix[probe->count], NULL)) {
                counter->matches_only = true;
                break;
            }
            ++probe->count;
        }
    }
    if (counter->matches_only) {
        for (size_t row_index = 0; row_index < probe->count; ++row_index) {
            sxml_byte_view key;
            if (!read_field(probe->prefix[row_index], plan->fields[plan->instructions[0].operand], &key)) {
                counter->is_supported = false;
                return SXML_STATUS_OK;
            }
            if (key.bytes != NULL) {
                /* These keys fit the inline table and need no allocation. */
                const sxml_status status = count_key(counter->table, key, 0);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
            }
        }
        /* An empty probe has no predicates to evaluate. Missing keys on
           nonempty probes still require validating the opposite input. */
        if (probe->count == 0) {
            return SXML_STATUS_OK;
        }
    }

    sxml_node_reference row;
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(sides->input);
    const uint32_t node_count = sxml_tree_get_node_count(sides->root.tree);
    static const sxml_node_test element = {.node_kind = SXML_NODE_KIND_ELEMENT,
        .name_test.name_test_kind = SXML_NAME_TEST_KIND_ANY_NAME};
    for (uint64_t ordinal = 1; ordinal <= sides->input_count; ++ordinal) {
        sxml_iteration_step value;
        const sxml_status status = sxml_sequence_iterator_next(&iterator, NULL, &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        counter->is_supported = value.has_item && sxml_item_get_node(value.item, &row) == SXML_STATUS_OK &&
            row.tree == sides->root.tree && row.namespace_number == 0 && row.node_index.index < node_count &&
            sxml_arena_test_simple_node(row, &element) == SXML_ARENA_ANSWER_YES;
        if (!counter->is_supported) {
            return SXML_STATUS_OK;
        }
        counter->steps += 3;
        const sxml_status counted = count_attributes(counter, row, ordinal);
        if (counted != SXML_STATUS_OK || !counter->is_supported) {
            return counted;
        }
    }
    return SXML_STATUS_OK;
}

static int compare_counts(const void *left, const void *right) {
    const sxml_byte_view left_key = (*(const key_count *const *)left)->key;
    const sxml_byte_view right_key = (*(const key_count *const *)right)->key;
    const size_t common = left_key.byte_count < right_key.byte_count ? left_key.byte_count
                                                                     : right_key.byte_count;
    const int order = common == 0 ? 0 : memcmp(left_key.bytes, right_key.bytes, common);
    return order != 0 ? order
                      : (left_key.byte_count > right_key.byte_count) -
                            (left_key.byte_count < right_key.byte_count);
}

static sxml_status sort_counts(count_table *table) {
    if (table->load == 0) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate_array(table->allocator,
        (sxml_array_allocation_request){.element_count = table->load, .element_size = sizeof(key_count *),
            .element_alignment = alignof(key_count *)}, &memory);
    if (status == SXML_STATUS_OK) {
        table->ordered = (key_count **)memory;
        size_t used = 0;
        for (size_t slot_index = 0; slot_index < table->capacity; ++slot_index) {
            if (table->slots[slot_index].key.bytes != NULL) {
                table->ordered[used++] = &table->slots[slot_index];
            }
        }
        qsort((void *)table->ordered, table->load, sizeof(*table->ordered), compare_counts);
    }
    return status;
}

enum { SXML_REGISTER_COUNT_DIGITS = 20 };

static sxml_byte_view count_text(uint64_t count, uint8_t digits[static SXML_REGISTER_COUNT_DIGITS]) {
    size_t start = SXML_REGISTER_COUNT_DIGITS;
    do {
        digits[--start] = (uint8_t)('0' + count % 10);
        count /= 10;
    } while (count != 0);
    return (sxml_byte_view){.bytes = digits + start, .byte_count = SXML_REGISTER_COUNT_DIGITS - start};
}

typedef enum child_match {
    SXML_CHILD_MATCH_NONE,
    SXML_CHILD_MATCH_FOUND,
    SXML_CHILD_MATCH_UNSUPPORTED,
} child_match;

static child_match find_matching_child(sxml_node_reference row, const sxml_register_plan *plan,
                                       uint64_t *examined) {
    sxml_named_axis_cursor children;
    sxml_arena_named_axis_start(row, (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = plan->indexed_element}, &children);
    sxml_node_reference child;
    while (sxml_arena_named_axis_next_counted(&children, &child, examined)) {
        uint8_t checked = 0;
        while (checked < plan->field_count) {
            sxml_byte_view value;
            if (!read_field(child, plan->fields[checked], &value)) {
                return SXML_CHILD_MATCH_UNSUPPORTED;
            }
            if (value.bytes == NULL || !sxml_byte_view_equals(value, plan->parts[checked].literal)) {
                break;
            }
            ++checked;
        }
        if (checked == plan->field_count) {
            return SXML_CHILD_MATCH_FOUND;
        }
    }
    return SXML_CHILD_MATCH_NONE;
}

typedef struct witness_prefix {
    sxml_node_index origin;
    sxml_name_identifier row_name;
    sxml_name_identifier witness_name;
    sxml_register_field fields[SXML_REGISTER_MAX_TEXT];
    size_t lengths[SXML_REGISTER_MAX_TEXT];
    size_t count;
    uint8_t field_count;
    bool is_exhausted;
    uint32_t numbers[];
} witness_prefix;

static witness_prefix *find_witness_prefix(sxml_node_reference root, const sxml_register_plan *plan) {
    witness_prefix *prefix = root.tree->optimizations[SXML_TREE_OPTIMIZATION_WITNESS_PREFIX];
    if (prefix == NULL || prefix->origin.index != root.node_index.index ||
        prefix->row_name.index != plan->path.steps[0].name.index ||
        prefix->witness_name.index != plan->indexed_element.index || prefix->field_count != plan->field_count ||
        (prefix->count < plan->minimum && !prefix->is_exhausted)) {
        return NULL;
    }
    const uint8_t *text = (const uint8_t *)(prefix->numbers + prefix->count);
    for (size_t field = 0; field < prefix->field_count; ++field) {
        if (prefix->fields[field].child.index != plan->fields[field].child.index ||
            prefix->fields[field].attribute.index != plan->fields[field].attribute.index ||
            !sxml_byte_view_equals(plan->parts[field].literal,
                (sxml_byte_view){.bytes = text, .byte_count = prefix->lengths[field]})) {
            return NULL;
        }
        text += prefix->lengths[field];
    }
    return prefix;
}

/* The rows found so far, as node numbers in document order. */
typedef struct witness_rows {
    const uint32_t *numbers;
    size_t count;
    /* Fewer rows than the limit exist. */
    bool is_exhausted;
} witness_rows;

static witness_prefix *remember_witness_prefix(sxml_node_reference root, const sxml_register_plan *plan,
                                               witness_rows rows) {
    const size_t count = rows.count;
    sxml_tree *tree = root.tree;
    if (tree->optimizations[SXML_TREE_OPTIMIZATION_WITNESS_PREFIX] != NULL) {
        return NULL;
    }
    size_t length = 0;
    for (size_t field = 0; field < plan->field_count; ++field) {
        if (plan->parts[field].literal.byte_count > 4096 - length) {
            return NULL;
        }
        length += plan->parts[field].literal.byte_count;
    }
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(witness_prefix) + count * sizeof(uint32_t) + length,
                .alignment = alignof(witness_prefix)}, &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    witness_prefix *prefix = memory;
    *prefix = (witness_prefix){.origin = root.node_index, .row_name = plan->path.steps[0].name,
        .witness_name = plan->indexed_element, .count = count, .field_count = plan->field_count,
        .is_exhausted = rows.is_exhausted};
    memcpy(prefix->numbers, rows.numbers, count * sizeof(uint32_t));
    uint8_t *text = (uint8_t *)(prefix->numbers + count);
    for (size_t field = 0; field < plan->field_count; ++field) {
        prefix->fields[field] = plan->fields[field];
        prefix->lengths[field] = plan->parts[field].literal.byte_count;
        if (prefix->lengths[field] != 0) {
            memcpy(text, plan->parts[field].literal.bytes, prefix->lengths[field]);
            text += prefix->lengths[field];
        }
    }
    tree->optimizations[SXML_TREE_OPTIMIZATION_WITNESS_PREFIX] = prefix;
    return prefix;
}

sxml_status sxml_register_filtered_prefix_run(sxml_dynamic_context *context,
    const sxml_register_tree_request *request, sxml_register_outcome *outcome) {
    const sxml_register_plan *plan = request->plan;
    const sxml_node_reference root = request->root;
    outcome->handled = false;
    uint64_t budget;
    if (!root.tree->has_untyped_xml_attributes || !sxml_dynamic_context_plan_budget(context, &budget)) {
        return SXML_STATUS_OK;
    }
    const sxml_name_identifier name = plan->path.steps[0].name;
    witness_prefix *prefix = find_witness_prefix(root, plan);
    if (prefix != NULL) {
        const size_t count = prefix->count <= plan->minimum ? prefix->count : (size_t)plan->minimum;
        if (count >= budget) {
            return SXML_STATUS_OK;
        }
        sxml_status status = sxml_dynamic_context_charge_steps(context, count + 1);
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_view_stored_nodes(context->item_heap,
                (sxml_stored_node_span){.tree = root.tree, .numbers = prefix->numbers,
                    .count = count, .common_name = name, .common_kind = SXML_NODE_KIND_ELEMENT,
                    .is_document_ordered = true}, &outcome->result);
        }
        outcome->handled = true;
        return status;
    }
    void *memory = NULL;
    if (sxml_allocator_allocate_array(context->allocator,
            (sxml_array_allocation_request){.element_count = (size_t)plan->minimum,
                .element_size = sizeof(uint32_t), .element_alignment = alignof(uint32_t)},
            &memory) != SXML_STATUS_OK) {
        return SXML_STATUS_OK;
    }
    uint32_t *numbers = memory;
    size_t count = 0;
    uint64_t examined = 0;
    bool supported = true;
    sxml_named_axis_cursor rows;
    sxml_node_number_view postings;
    const bool indexed = (context->maximum_evaluation_step_count == UINT64_MAX ||
        (uint64_t)root.tree->node_count * 2 <= budget) && sxml_arena_find_named_children(root, name, &postings);
    size_t position = 0;
    if (!indexed) {
        sxml_arena_named_axis_start(root, (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = name}, &rows);
    }
    while (supported && examined < budget && count < plan->minimum) {
        sxml_node_reference row;
        if (indexed) {
            if (position == postings.count) {
                break;
            }
            row = (sxml_node_reference){.tree = root.tree, .node_index = {.index = postings.numbers[position++]}};
            examined += 1;
        } else if (!sxml_arena_named_axis_next_counted(&rows, &row, &examined)) {
            break;
        }
        const child_match match = find_matching_child(row, plan, &examined);
        supported = match != SXML_CHILD_MATCH_UNSUPPORTED;
        if (match == SXML_CHILD_MATCH_FOUND) {
            numbers[count++] = row.node_index.index;
        }
    }
    sxml_status status = SXML_STATUS_OK;
    if (supported && examined < budget) {
        status = sxml_dynamic_context_charge_steps(context, examined);
        if (status == SXML_STATUS_OK) {
            prefix = examined >= 1024 ? remember_witness_prefix(root, plan,
                (witness_rows){.numbers = numbers, .count = count,
                    .is_exhausted = count < plan->minimum}) : NULL;
            const sxml_stored_node_span span = {.tree = root.tree,
                .numbers = prefix != NULL ? prefix->numbers : numbers, .count = count,
                .common_name = name, .common_kind = SXML_NODE_KIND_ELEMENT, .is_document_ordered = true};
            status = prefix != NULL
                ? sxml_sequence_view_stored_nodes(context->item_heap, span, &outcome->result)
                : sxml_sequence_make_stored_node_vector(context->item_heap, span, &outcome->result);
        }
        outcome->handled = true;
    }
    sxml_allocator_release(context->allocator, numbers);
    return status;
}

sxml_status sxml_register_child_count_report_run(sxml_dynamic_context *context,
    const sxml_register_tree_request *request, sxml_register_outcome *outcome) {
    const sxml_register_plan *plan = request->plan;
    outcome->handled = false;
    uint64_t remaining;
    if (!sxml_dynamic_context_plan_budget(context, &remaining)) {
        return SXML_STATUS_OK;
    }
    sxml_named_child_count counts[SXML_REGISTER_MAX_TEXT];
    for (uint8_t index = 0; index < plan->field_count; ++index) {
        counts[index].name = plan->fields[index].child;
    }
    const uint64_t examined = sxml_arena_count_named_children(request->root, counts, plan->field_count);
    if (examined > remaining) {
        return SXML_STATUS_OK;
    }
    outcome->handled = true;
    sxml_status status = sxml_dynamic_context_charge_steps(context, examined);
    sxml_output_buffer *buffer = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_output_buffer_create(context->allocator,
            &(sxml_output_buffer_configuration){.allocator = context->allocator}, &buffer);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_output_stream stream = sxml_output_buffer_as_output_stream(buffer);
        for (uint8_t index = 0; status == SXML_STATUS_OK && index < plan->field_count; ++index) {
            if (index != 0 && plan->separator.byte_count != 0) {
                status = sxml_output_stream_write(stream, plan->separator);
            }
            if (status == SXML_STATUS_OK && plan->parts[index].literal.byte_count != 0) {
                status = sxml_output_stream_write(stream, plan->parts[index].literal);
            }
            if (status == SXML_STATUS_OK) {
                uint8_t digits[SXML_REGISTER_COUNT_DIGITS];
                status = sxml_output_stream_write(stream, count_text(counts[index].count, digits));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = finish_text(context->item_heap, sxml_output_buffer_get_bytes(buffer), &outcome->result);
        }
    }
    sxml_output_buffer_destroy(buffer);
    return status;
}

static bool tally_attributes(const sxml_register_plan *plan, sxml_node_reference parent,
                              uint64_t *tally) {
    const sxml_arena_attribute_lookup lookup = {.parent = parent,
        .element_name = plan->indexed_element, .attribute_name = plan->indexed_attribute,
        .value = plan->indexed_value, .only_if_built = plan->reduction != SXML_REGISTER_COUNT};
    sxml_arena_attribute_matches matches;
    sxml_node_reference row;
    const bool stops_early = plan->reduction != SXML_REGISTER_COUNT;
    if (sxml_arena_tree_lookup_attribute(&lookup, &matches)) {
        while (sxml_arena_tree_next_attribute_match(&matches, &row)) {
            ++*tally;
            if (stops_early) {
                break;
            }
        }
        return true;
    }
    sxml_named_axis_cursor children;
    sxml_arena_named_axis_start(parent, (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = lookup.element_name}, &children);
    const sxml_register_field field = {.attribute = lookup.attribute_name};
    while (sxml_arena_named_axis_next(&children, &row)) {
        sxml_byte_view value;
        if (!read_field(row, field, &value)) {
            return false;
        }
        if (value.bytes != NULL && sxml_byte_view_equals(value, lookup.value)) {
            ++*tally;
            if (stops_early) {
                break;
            }
        }
    }
    return true;
}

static bool read_inline_integer(sxml_item item, int64_t *value) {
    if (item.representation == SXML_ITEM_REPRESENTATION_INTEGER) {
        *value = item.payload.integer;
        return true;
    }
    sxml_node_reference node;
    sxml_byte_view text;
    return sxml_item_get_node(item, &node) == SXML_STATUS_OK && node.namespace_number == 0 &&
           node.tree->is_completed_arena && sxml_arena_flat_untyped_text(node, &text) &&
           sxml_lexical_read_inline_integer(text, value);
}

/* An integer binary instruction with its constant operand. */
typedef struct integer_projection {
    sxml_register_instruction operation;
    int64_t operand;
} integer_projection;

static bool project_integer(integer_projection projection, int64_t value, int64_t *result) {
    const int64_t operand = projection.operand;
    const int64_t left = projection.operation.target == 1 ? operand : value;
    const int64_t right = projection.operation.target == 0 ? operand : value;
    return sxml_operator_inline_integer_value((sxml_arithmetic_operator)projection.operation.operand,
                                              (sxml_integer_operands){.left_operand = left, .right_operand = right}, result);
}

/* A projection of a stored sequence of count values. */
typedef struct projected_values {
    sxml_sequence values;
    uint64_t count;
    integer_projection projection;
} projected_values;

/* An affine projection of consecutive integers is an arithmetic
   progression. If both endpoints fit, every projected value fits. */
static bool sum_affine_range(const projected_values *input, int64_t *sum) {
    const uint64_t count = input->count;
    sxml_integer_range range;
    int64_t first;
    int64_t last;
    if (!sxml_sequence_read_integer_range(input->values, &range) ||
        !project_integer(input->projection, range.first_integer, &first) ||
        !project_integer(input->projection, range.last_integer, &last)) {
        return false;
    }
    int64_t term;
    const bool odd_count = count % 2 != 0;
    if (odd_count) {
        const int64_t low = first < last ? first : last;
        const int64_t high = first < last ? last : first;
        term = low + (int64_t)(((uint64_t)high - (uint64_t)low) / 2);
    } else {
        if (!sxml_operator_inline_integer_value(SXML_ARITHMETIC_OPERATOR_ADD,
                (sxml_integer_operands){.left_operand = first, .right_operand = last}, &term)) {
            return false;
        }
    }
    const int64_t factor = (int64_t)(odd_count ? count : count / 2);
    return sxml_operator_inline_integer_value(SXML_ARITHMETIC_OPERATOR_MULTIPLY,
        (sxml_integer_operands){.left_operand = term, .right_operand = factor}, sum);
}

sxml_status sxml_register_integer_plan_run(sxml_dynamic_context *context,
                                           const sxml_register_integer_request *inputs,
                                           sxml_register_outcome *outcome) {
    const sxml_register_plan *plan = inputs->plan;
    outcome->handled = false;
    uint64_t remaining;
    if (!sxml_dynamic_context_plan_budget(context, &remaining) ||
        context->maximum_evaluation_depth != SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH) {
        return SXML_STATUS_OK;
    }
    const bool scans_path = inputs->root.tree != NULL;
    const sxml_sequence_representation representation = sxml_sequence_get_representation(inputs->values);
    if (representation == SXML_SEQUENCE_REPRESENTATION_LAZY ||
        representation == SXML_SEQUENCE_REPRESENTATION_CONCATENATION) {
        return SXML_STATUS_OK;
    }
    uint64_t count = scans_path ? inputs->root.tree->node_count : 0;
    if (remaining < 64 || (!scans_path && sxml_sequence_count(inputs->values, NULL, &count) != SXML_STATUS_OK) ||
        count > (remaining - 64) / 8) {
        return SXML_STATUS_OK;
    }
    const uint64_t budget_bound = 64 + count * 8;
    sxml_sequence_iterator cursor = {0};
    sxml_register_path_producer path = {.path = &plan->path};
    sxml_node_reference row = {0};
    sxml_item value = {0};
    int64_t integer = 0;
    int64_t sum = 0;
    size_t program_counter = 0;
    for (uint64_t steps = 1; steps <= budget_bound; steps += 1) {
        const sxml_register_instruction instruction = plan->instructions[program_counter++];
        switch ((unsigned)instruction.opcode) {
        case SXML_REGISTER_OPEN_VALUES:
            if (scans_path) {
                sxml_register_path_open(&path, inputs->root, &plan->path);
            } else {
                cursor = sxml_sequence_iterator_start(inputs->values);
            }
            break;
        case SXML_REGISTER_OPEN_REDUCTION:
            sum = 0;
            break;
        case SXML_REGISTER_NEXT_VALUE: {
            if (scans_path) {
                if (!resume_path(&path, &row, NULL)) {
                    program_counter = instruction.target;
                }
                break;
            }
            sxml_iteration_step next;
            const sxml_status status = sxml_sequence_iterator_next(&cursor, NULL, &next);
            if (status != SXML_STATUS_OK) {
                return SXML_STATUS_OK;
            }
            if (!next.has_item) {
                program_counter = instruction.target;
            } else {
                value = next.item;
            }
            break;
        }
        case SXML_REGISTER_CAST_INTEGER:
            if (scans_path) {
                sxml_byte_view text;
                if (!sxml_arena_flat_untyped_text(row, &text) ||
                    !sxml_lexical_read_inline_integer(text, &integer)) {
                    return SXML_STATUS_OK;
                }
            } else if (!read_inline_integer(value, &integer)) {
                return SXML_STATUS_OK;
            }
            break;
        case SXML_REGISTER_INTEGER_BINARY: {
            if (value.representation != SXML_ITEM_REPRESENTATION_INTEGER ||
                !project_integer((integer_projection){.operation = instruction, .operand = inputs->operand},
                                 value.payload.integer, &integer)) {
                return SXML_STATUS_OK;
            }
            break;
        }
        case SXML_REGISTER_AFFINE_SUM:
            if (sum_affine_range(&(projected_values){.values = inputs->values, .count = count,
                                     .projection = {.operation = plan->instructions[instruction.operand],
                                                    .operand = inputs->operand}},
                                 &sum)) {
                program_counter = instruction.target;
            }
            break;
        case SXML_REGISTER_ADD_INTEGER:
            if (!sxml_operator_inline_integer_value(SXML_ARITHMETIC_OPERATOR_ADD,
                    (sxml_integer_operands){.left_operand = sum, .right_operand = integer}, &sum)) {
                return SXML_STATUS_OK;
            }
            program_counter = instruction.target;
            break;
        case SXML_REGISTER_FINISH_REDUCTION: {
            const sxml_status status = sxml_dynamic_context_charge_steps(context, steps);
            outcome->handled = status == SXML_STATUS_OK;
            if (outcome->handled) {
                outcome->result = sxml_sequence_from_item(sxml_atomic_item_from_integer(sum));
            }
            return status;
        }
        default:
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    return SXML_STATUS_OK;
}

enum {
    SXML_FILTERED_PATH_MAX_ROWS = 1 << 20,
    SXML_FILTERED_PATH_MAX_KEYS = 4096,
    SXML_FILTERED_PATH_MAX_TEXT = 1 << 20,
};

typedef struct filtered_group_key {
    uint32_t offset;
    uint32_t length;
} filtered_group_key;

/* The filter and grouping key describe a column of dictionary codes.
   Counts are rebuilt on every evaluation. Offsets and inline bytes keep
   the projection independent of the query and arena addresses. */
typedef struct filtered_group_projection {
    sxml_forward_path_step steps[SXML_FORWARD_PATH_MAX_STEPS];
    sxml_node_index origin;
    sxml_name_identifier attribute;
    sxml_register_field group_key;
    size_t step_count;
    size_t literal_size;
    size_t row_count;
    size_t key_count;
    bool is_ready;
    uint32_t codes[];
} filtered_group_projection;

typedef struct filtered_group_execution {
    filtered_group_projection *entry;
    uint32_t *collected;
    size_t count;
    size_t capacity;
    bool records;
} filtered_group_execution;

static filtered_group_key *projection_dictionary(filtered_group_projection *projection) {
    return (filtered_group_key *)(projection->codes + projection->row_count);
}

static uint8_t *projection_text(filtered_group_projection *projection) {
    return (uint8_t *)(projection_dictionary(projection) + projection->key_count);
}

/* What follows a projection's header: the filter literal, one code per
   recorded row, and the dictionary of the counted keys. A projection
   that is not ready has no codes and no table. */
typedef struct projection_contents {
    sxml_byte_view literal;
    const uint32_t *codes;
    const count_table *table;
} projection_contents;

static filtered_group_projection *make_projection(sxml_tree *tree, const filtered_group_projection *key,
                                                  const projection_contents *contents) {
    const sxml_byte_view literal = contents->literal;
    const count_table *table = contents->table;
    size_t text_bytes = literal.byte_count;
    if (table != NULL) {
        for (size_t key_index = 0; key_index < table->load; ++key_index) {
            const size_t length = table->ordered[key_index]->key.byte_count;
            if (length > SXML_FILTERED_PATH_MAX_TEXT - text_bytes) {
                return NULL;
            }
            text_bytes += length;
        }
    }
    const size_t code_bytes = key->row_count * sizeof(uint32_t);
    const size_t dictionary_bytes = key->key_count * sizeof(filtered_group_key);
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(*key) + code_bytes + dictionary_bytes + text_bytes,
                .alignment = alignof(filtered_group_projection)}, &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    filtered_group_projection *entry = memory;
    *entry = *key;
    if (code_bytes != 0) {
        memcpy(entry->codes, contents->codes, code_bytes);
    }
    uint8_t *text = projection_text(entry);
    if (literal.byte_count != 0) {
        memcpy(text, literal.bytes, literal.byte_count);
    }
    size_t offset = literal.byte_count;
    if (table != NULL) {
        filtered_group_key *dictionary = projection_dictionary(entry);
        for (size_t key_index = 0; key_index < table->load; ++key_index) {
            const key_count *item = table->ordered[key_index];
            dictionary[item->code] = (filtered_group_key){.offset = (uint32_t)offset,
                .length = (uint32_t)item->key.byte_count};
            if (item->key.byte_count != 0) {
                memcpy(text + offset, item->key.bytes, item->key.byte_count);
            }
            offset += item->key.byte_count;
        }
    }
    return entry;
}

static filtered_group_execution open_filtered_group(sxml_node_reference root, const sxml_register_plan *plan) {
    filtered_group_execution execution = {0};
    if (plan->indexed_attribute.index == 0 || plan->instructions[0].opcode != SXML_REGISTER_OPEN_PATH ||
        plan->instructions[2].opcode != SXML_REGISTER_OPEN_HASH || root.tree->node_count < 4096 ||
        plan->indexed_value.byte_count > 4096) {
        return execution;
    }
    void **slot = &root.tree->optimizations[SXML_TREE_OPTIMIZATION_FILTERED_PATH];
    filtered_group_projection *entry = *slot;
    if (entry == NULL) {
        filtered_group_projection key = {.origin = root.node_index, .attribute = plan->indexed_attribute,
            .group_key = plan->group_key, .step_count = plan->path.count,
            .literal_size = plan->indexed_value.byte_count};
        memcpy(key.steps, plan->path.steps, plan->path.count * sizeof(*key.steps));
        *slot = make_projection(root.tree, &key, &(projection_contents){.literal = plan->indexed_value});
        return execution;
    }
    if (entry->origin.index != root.node_index.index || entry->attribute.index != plan->indexed_attribute.index ||
        entry->group_key.child.index != plan->group_key.child.index ||
        entry->group_key.attribute.index != plan->group_key.attribute.index ||
        entry->step_count != plan->path.count || !sxml_byte_view_equals(plan->indexed_value,
            (sxml_byte_view){.bytes = projection_text(entry), .byte_count = entry->literal_size})) {
        return execution;
    }
    for (size_t step_index = 0; step_index < entry->step_count; ++step_index) {
        if (entry->steps[step_index].axis != plan->path.steps[step_index].axis ||
            entry->steps[step_index].name.index != plan->path.steps[step_index].name.index) {
            return execution;
        }
    }
    execution.entry = entry;
    execution.records = !entry->is_ready;
    return execution;
}

static void record_group_code(sxml_allocator allocator, filtered_group_execution *execution, size_t code) {
    if (execution->count == SXML_FILTERED_PATH_MAX_ROWS || code >= SXML_FILTERED_PATH_MAX_KEYS) {
        execution->records = false;
        return;
    }
    if (execution->count == execution->capacity) {
        void *block = execution->collected;
        if (sxml_evaluator_grow(allocator, &(sxml_evaluator_growth){.elements = &block,
                .element_capacity = &execution->capacity, .element_count = execution->count,
                .required_count = execution->count + 1, .element_byte_count = sizeof(uint32_t),
                .alignment = alignof(uint32_t)}) != SXML_STATUS_OK) {
            execution->records = false;
            return;
        }
        execution->collected = block;
    }
    execution->collected[execution->count++] = (uint32_t)code;
}

/* Replaces the recording entry with a ready projection of a completed
   run. The filter literal is the one the entry was opened for. */
static void publish_filtered_group(sxml_tree *tree, const filtered_group_execution *execution,
                                   const count_table *table) {
    filtered_group_projection key = *execution->entry;
    key.is_ready = true;
    key.row_count = execution->count;
    key.key_count = table->load;
    filtered_group_projection *entry = make_projection(tree, &key, &(projection_contents){
        .literal = {.bytes = projection_text(execution->entry), .byte_count = execution->entry->literal_size},
        .codes = execution->collected, .table = table});
    if (entry != NULL) {
        tree->optimizations[SXML_TREE_OPTIMIZATION_FILTERED_PATH] = entry;
        sxml_allocator_release(tree->optimization_allocator, execution->entry);
    }
}

static sxml_status count_projection(count_table *table, filtered_group_projection *projection) {
    if (projection->key_count == 0) {
        return SXML_STATUS_OK;
    }
    if (projection->key_count > table->capacity) {
        void *memory = NULL;
        const sxml_status status = sxml_allocator_allocate_array(table->allocator,
            (sxml_array_allocation_request){.element_count = projection->key_count,
                .element_size = sizeof(key_count), .element_alignment = alignof(key_count)}, &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        table->slots = memory;
        table->owns_slots = true;
        table->capacity = projection->key_count;
    }
    table->load = projection->key_count;
    const filtered_group_key *dictionary = projection_dictionary(projection);
    const uint8_t *text = projection_text(projection);
    for (size_t key_index = 0; key_index < table->load; ++key_index) {
        table->slots[key_index] = (key_count){.key = {.bytes = text + dictionary[key_index].offset,
            .byte_count = dictionary[key_index].length}};
    }
    for (size_t row_index = 0; row_index < projection->row_count; ++row_index) {
        table->slots[projection->codes[row_index]].count += 1;
    }
    return SXML_STATUS_OK;
}

/* A tree request and the cursors its dispatch loop is specialized for. */
typedef struct register_program {
    const sxml_register_tree_request *request;
    /* A second cursor walks the inner path from a row of the first. */
    bool uses_inner;
    /* The first cursor reads a join's probe rows. */
    bool uses_join;
} register_program;

/* Specialize the dispatch loop for the common plan without a second cursor. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
static inline sxml_status run_register_program(sxml_dynamic_context *context, register_program program,
                                               sxml_register_outcome *outcome) {
    const sxml_register_plan *plan = program.request->plan;
    const sxml_node_reference root = program.request->root;
    const sxml_sequence input = program.request->input;
    const bool uses_inner = program.uses_inner;
    const bool uses_join = program.uses_join;
    /* Keep custom finite budgets in ordinary IR. A default-budget run
       can abandon its private result if the dispatch bound is exhausted. */
    const uint32_t node_count = sxml_tree_get_node_count(root.tree);
    const uint64_t estimated_bound = 64 + (uint64_t)node_count * 64;
    outcome->handled = false;
    uint64_t remaining;
    if (root.node_index.index >= node_count ||
        !sxml_dynamic_context_plan_budget(context, &remaining)) {
        return SXML_STATUS_OK;
    }
    const uint64_t budget_bound = estimated_bound < remaining ? estimated_bound : remaining;
    uint64_t input_count = 0;
    if (plan->input_rows.atom_kind != SXML_IR_ATOM_KIND_NONE) {
        const sxml_sequence_representation representation = sxml_sequence_get_representation(input);
        if ((representation != SXML_SEQUENCE_REPRESENTATION_EMPTY &&
             representation != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
             representation != SXML_SEQUENCE_REPRESENTATION_VECTOR) ||
            sxml_sequence_count(input, NULL, &input_count) != SXML_STATUS_OK || input_count > node_count) {
            return SXML_STATUS_OK;
        }
    }
    /* The verified program opens each cursor and the table before it reads
       them; starting them on their paths and the empty inline table keeps
       that visible here. */
    sxml_register_path_producer cursors[SXML_REGISTER_CURSOR_COUNT] = {{.path = &plan->path},
                                                                       {.path = &plan->inner_path}};
    join_probe probe = {.path = {.path = &plan->path}};
    filtered_group_execution filtered = !uses_join && !uses_inner ? open_filtered_group(root, plan)
                                                                 : (filtered_group_execution){0};
    const bool uses_projection = filtered.entry != NULL && filtered.entry->is_ready;
    key_count inline_keys[SXML_REGISTER_INLINE_KEYS] = {0};
    count_table table = {.allocator = context->allocator, .slots = inline_keys,
                         .capacity = SXML_REGISTER_INLINE_KEYS};
    uint64_t ordinal = 0;
    uint8_t digits[SXML_REGISTER_COUNT_DIGITS];
    sxml_node_reference rows[SXML_REGISTER_ROW_COUNT] = {0};
    sxml_byte_view text[SXML_REGISTER_MAX_TEXT] = {0};
    bool predicate = false;
    sxml_output_buffer *buffer = NULL;
    sxml_output_stream stream = {0};
    bool has_rows = false;
    bool supported = true;
    bool finished = false;
    bool returns_scalar = false;
    uint64_t tally = 0;
    uint64_t steps = 0;
    sxml_status status = SXML_STATUS_OK;
    size_t program_counter = 0;
    while (status == SXML_STATUS_OK && supported && !finished && steps < budget_bound) {
        const sxml_register_instruction instruction = plan->instructions[program_counter++];
        const uint8_t cursor_index = uses_inner ? instruction.operand : 0;
        sxml_node_reference *row = &rows[uses_inner ? instruction.row : 0];
        steps += 1;
        switch (instruction.opcode) {
        case SXML_REGISTER_OPEN_REDUCTION:
            tally = 0;
            break;
        case SXML_REGISTER_ATTRIBUTE_TALLY:
            supported = tally_attributes(plan, *row, &tally);
            if (tally != 0 && plan->reduction != SXML_REGISTER_COUNT) {
                program_counter = instruction.target;
            }
            break;
        case SXML_REGISTER_TALLY_JOIN: {
            const sxml_byte_view key = text[instruction.operand];
            const uint64_t count = key.bytes == NULL ? 0 : lookup(table, key)->count;
            supported = count <= INT64_MAX - tally;
            if (supported) {
                tally += count;
            }
            program_counter = instruction.target;
            break;
        }
        case SXML_REGISTER_TALLY:
            tally += 1;
            program_counter = instruction.target;
            break;
        case SXML_REGISTER_FINISH_REDUCTION:
            returns_scalar = true;
            finished = true;
            break;
        case SXML_REGISTER_BUILD_JOIN_COUNTS: {
            memset(inline_keys, 0, sizeof(inline_keys));
            table = (count_table){.allocator = context->allocator, .slots = inline_keys,
                                  .capacity = SXML_REGISTER_INLINE_KEYS};
            join_counter counter = {.table = &table, .probe = &probe,
                .group_key = plan->group_key, .steps = steps, .is_supported = supported};
            status = build_join_counts(&(join_sides){.plan = plan, .root = root, .input = input,
                                           .input_count = input_count}, &counter);
            steps = counter.steps;
            supported = counter.is_supported;
            break;
        }
        case SXML_REGISTER_OPEN_PATH: {
            const bool outer = cursor_index == 0;
            sxml_register_path_open(&cursors[cursor_index], outer ? root : *row,
                               outer ? &plan->path : &plan->inner_path);
            break;
        }
        case SXML_REGISTER_OPEN_TEXT:
            status = sxml_output_buffer_create(context->allocator,
                &(sxml_output_buffer_configuration){.allocator = context->allocator}, &buffer);
            if (status == SXML_STATUS_OK) {
                stream = sxml_output_buffer_as_output_stream(buffer);
            }
            break;
        case SXML_REGISTER_NEXT:
            if (uses_join && probe.position < probe.count) {
                *row = probe.prefix[probe.position++];
            } else if (uses_projection) {
                if (filtered.entry->row_count >= budget_bound - steps) {
                    supported = false;
                    break;
                }
                steps += filtered.entry->row_count;
                status = count_projection(&table, filtered.entry);
                program_counter = instruction.target;
            } else if (!resume_path(uses_join ? &probe.path : &cursors[cursor_index], row, NULL)) {
                program_counter = instruction.target;
            }
            ++ordinal;
            break;
        case SXML_REGISTER_OPEN_HASH:
            memset(inline_keys, 0, sizeof(inline_keys));
            table = (count_table){.allocator = context->allocator, .slots = inline_keys,
                                  .capacity = SXML_REGISTER_INLINE_KEYS};
            break;
        case SXML_REGISTER_HASH_COUNT: {
            sxml_byte_view key;
            supported = read_field(*row, plan->group_key, &key);
            if (supported) {
                status = count_key(&table, key, ordinal);
                if (filtered.records && status == SXML_STATUS_OK) {
                    const sxml_byte_view selected = key.bytes != NULL ? key : SXML_BYTE_VIEW_FROM_LITERAL("");
                    record_group_code(context->allocator, &filtered, lookup(table, selected)->code);
                }
            }
            break;
        }
        case SXML_REGISTER_SORT_KEYS:
            status = sort_counts(&table);
            break;
        case SXML_REGISTER_NEXT_KEY:
            /* SORT_KEYS precedes this in a verified program; an empty table
               has no ordered keys. */
            if (table.position == table.load || table.ordered == NULL) {
                program_counter = instruction.target;
            } else {
                const key_count *entry = table.ordered[table.position++];
                text[0] = entry->key;
                text[1] = count_text(entry->count, digits);
            }
            break;
        case SXML_REGISTER_LOOKUP_COUNT: {
            const sxml_byte_view key = text[instruction.operand];
            text[instruction.target] = count_text(key.bytes == NULL ? 0 : lookup(table, key)->count,
                                             digits);
            break;
        }
        case SXML_REGISTER_READ_FIELD:
            supported = read_field(*row, plan->fields[instruction.operand], &text[instruction.target]);
            break;
        case SXML_REGISTER_DECIMAL_GE: {
            const decimal_guard guard = {.text = text[instruction.operand], .minimum = plan->minimum};
            decimal_test test = decimal_ge(guard);
            if (test == SXML_DECIMAL_TEST_UNSUPPORTED) {
                test = general_decimal_ge(context->item_heap, guard);
            }
            supported = test != SXML_DECIMAL_TEST_UNSUPPORTED;
            predicate = test == SXML_DECIMAL_TEST_PASSES;
            break;
        }
        case SXML_REGISTER_TEXT_EQUALS:
            predicate = text[instruction.operand].bytes != NULL &&
                sxml_byte_view_equals(text[instruction.operand], plan->indexed_value);
            break;
        case SXML_REGISTER_JUMP_FALSE:
            if (!predicate) {
                program_counter = instruction.target;
            }
            break;
        case SXML_REGISTER_APPEND_ROW:
            if (has_rows && plan->separator.byte_count != 0) {
                status = sxml_output_stream_write(stream, plan->separator);
            }
            if (status == SXML_STATUS_OK) {
                status = append_row(stream, plan, text);
            }
            has_rows = true;
            break;
        case SXML_REGISTER_JUMP:
            program_counter = instruction.target;
            break;
        case SXML_REGISTER_FINISH_TEXT:
            finished = true;
            break;
        case SXML_REGISTER_OPEN_VALUES:
        case SXML_REGISTER_NEXT_VALUE:
        case SXML_REGISTER_CAST_INTEGER:
        case SXML_REGISTER_INTEGER_BINARY:
        case SXML_REGISTER_ADD_INTEGER:
        case SXML_REGISTER_AFFINE_SUM:
        case SXML_REGISTER_OPEN_DISTINCT:
        case SXML_REGISTER_NEXT_INDEX:
        case SXML_REGISTER_NEXT_MEMBER:
        case SXML_REGISTER_ADD_DISTINCT:
        case SXML_REGISTER_FINISH_DISTINCT:
        case SXML_REGISTER_APPEND_MAP_KEYS:
        case SXML_REGISTER_COUNT_COLLECTION:
        case SXML_REGISTER_READ_STRING_LENGTH:
        case SXML_REGISTER_TEST_STRING_CONTAINS:
        case SXML_REGISTER_SUM_POLYNOMIAL:
        case SXML_REGISTER_REPORT_CHILD_COUNTS:
        case SXML_REGISTER_CHILD_WITNESS_PREFIX:
            status = SXML_STATUS_INVALID_ARGUMENT;
            break;
        }
    }
    outcome->handled = supported && (finished || status != SXML_STATUS_OK);
    if (status == SXML_STATUS_OK && finished) {
        status = sxml_dynamic_context_charge_steps(context, steps);
        if (status == SXML_STATUS_OK) {
            if (returns_scalar) {
                outcome->result = sxml_sequence_from_item(plan->reduction == SXML_REGISTER_COUNT
                    ? sxml_atomic_item_from_integer((int64_t)tally)
                    : (tally != 0) == (plan->reduction == SXML_REGISTER_EXISTS)
                        ? sxml_atomic_item_true() : sxml_atomic_item_false());
            } else {
                status = finish_text(context->item_heap, sxml_output_buffer_get_bytes(buffer),
                                     &outcome->result);
            }
        }
    }
    if (filtered.records && finished && status == SXML_STATUS_OK) {
        publish_filtered_group(root.tree, &filtered, &table);
    }
    sxml_allocator_release(context->allocator, filtered.collected);
    sxml_allocator_release(context->allocator, (void *)table.ordered);
    if (table.owns_slots) {
        sxml_allocator_release(context->allocator, table.slots);
    }
    sxml_output_buffer_destroy(buffer);
    return status;
}

sxml_status sxml_register_plan_run(sxml_dynamic_context *context, const sxml_register_tree_request *request,
                                   sxml_register_outcome *outcome) {
    const sxml_register_plan *plan = request->plan;
    if (plan->instructions[0].opcode == SXML_REGISTER_BUILD_JOIN_COUNTS) {
        return run_register_program(context,
            (register_program){.request = request, .uses_join = true}, outcome);
    }
    if (plan->inner_path.count != 0) {
        return run_register_program(context,
            (register_program){.request = request, .uses_inner = true}, outcome);
    }
    return run_register_program(context, (register_program){.request = request}, outcome);
}
