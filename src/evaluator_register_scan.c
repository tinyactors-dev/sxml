#include "register_plan_internal.h"

#include "evaluator_internal.h"
#include "memory_internal.h"
#include "xdm_internal.h"
#include "xdm_map_internal.h"

#include <stdalign.h>
#include <string.h>

typedef struct sxml_array_members {
    sxml_item array;
    const sxml_sequence *flat;
    sxml_sequence_iterator items;
    size_t index;
    size_t count;
    bool reads_items;
} sxml_array_members;

/* A speculative scan must never resume a producer or force its errors. */
static bool is_stored_sequence(sxml_sequence sequence) {
    switch (sxml_sequence_get_representation(sequence)) {
    case SXML_SEQUENCE_REPRESENTATION_EMPTY:
    case SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM:
    case SXML_SEQUENCE_REPRESENTATION_VECTOR:
    case SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE:
    case SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE:
        return true;
    case SXML_SEQUENCE_REPRESENTATION_CONCATENATION:
    case SXML_SEQUENCE_REPRESENTATION_LAZY:
        return false;
    }
    return false;
}

static bool starts_stored_cursor(sxml_sequence sequence, sxml_sequence_iterator *iterator) {
    if (!is_stored_sequence(sequence)) {
        return false;
    }
    *iterator = sxml_sequence_iterator_start(sequence);
    return true;
}

static bool next_array_item(sxml_array_members *members, uint64_t waiting_steps,
                             uint64_t *steps, sxml_iteration_step *item) {
    for (;;) {
        if (members->reads_items) {
            if (sxml_sequence_iterator_next(&members->items, NULL, item) != SXML_STATUS_OK) {
                return false;
            }
            if (item->has_item) {
                return true;
            }
            members->reads_items = false;
        }
        if (members->index == members->count) {
            *item = (sxml_iteration_step){0};
            return true;
        }
        if (*steps >= waiting_steps) {
            return false;
        }
        *steps += 1;
        const size_t index = members->index++;
        sxml_sequence member;
        if (members->flat != NULL) {
            member = members->flat[index];
        } else if (sxml_array_get_member(members->array, index, &member) != SXML_STATUS_OK) {
            return false;
        }
        const uint8_t representation = member.content.representation;
        if (representation == SXML_ITEM_REPRESENTATION_NONE) {
            continue;
        }
        if (representation < SXML_ITEM_REPRESENTATION_FIRST_SEQUENCE_CELL) {
            *item = (sxml_iteration_step){.has_item = true, .item = member.content};
            return true;
        }
        if (!starts_stored_cursor(member, &members->items)) {
            return false;
        }
        members->reads_items = true;
    }
}

static bool next_indexed_members(sxml_item array, const sxml_sequence *flat, sxml_item index, size_t count,
                                  sxml_array_members *members) {
    if (index.representation != SXML_ITEM_REPRESENTATION_INTEGER || index.payload.integer <= 0 ||
        (uint64_t)index.payload.integer > count) {
        return false;
    }
    sxml_sequence nested;
    const size_t member_index = (size_t)index.payload.integer - 1;
    if (flat != NULL) {
        nested = flat[member_index];
    } else if (sxml_array_get_member(array, member_index, &nested) != SXML_STATUS_OK) {
        return false;
    }
    if (nested.content.representation != SXML_ITEM_REPRESENTATION_ARRAY_CELL) {
        return false;
    }
    *members = (sxml_array_members){.array = nested.content};
    sxml_sequence_view view;
    if (sxml_array_read_flat_members(members->array, &view)) {
        members->flat = view.sequences;
        members->count = view.sequence_count;
        return true;
    }
    return sxml_array_get_size(members->array, &members->count) == SXML_STATUS_OK;
}

static bool append_new_member(const sxml_register_plan *plan, sxml_item membership, sxml_item item,
                              size_t count, uint64_t *seen, sxml_sequence_builder *output) {
    if (item.representation != SXML_ITEM_REPRESENTATION_INTEGER ||
        item.type_or_node_index != SXML_TYPE_XS_INTEGER ||
        item.payload.integer <= 0 || (uint64_t)item.payload.integer > count) {
        return false;
    }
    const size_t index = (size_t)item.payload.integer - 1;
    const uint64_t bit = UINT64_C(1) << (index % 64);
    if ((seen[index / 64] & bit) != 0) {
        return true;
    }
    seen[index / 64] |= bit;
    if (membership.representation != 0) {
        bool present;
        if (sxml_map_has_key(membership, item, &present) != SXML_STATUS_OK) {
            return false;
        }
        if (present != plan->keeps_present) {
            return true;
        }
    }
    return sxml_sequence_builder_append_item(output, item) == SXML_STATUS_OK;
}

static bool run_scan(sxml_dynamic_context *context, const sxml_register_plan *plan,
                      const sxml_register_distinct_inputs *inputs, size_t count,
                      uint64_t *seen, sxml_sequence_builder *output, uint64_t steps,
                      uint64_t remaining, sxml_sequence *result) {
    sxml_sequence_iterator indexes;
    sxml_array_members members;
    sxml_iteration_step item;
    sxml_sequence_view flat = {0};
    (void)sxml_array_read_flat_members(inputs->array, &flat);
    for (size_t pc = 0; steps < remaining; ++steps) {
        const sxml_register_instruction instruction = plan->instructions[pc++];
        switch ((unsigned)instruction.opcode) {
        case SXML_REGISTER_OPEN_DISTINCT:
            if (!starts_stored_cursor(inputs->indexes, &indexes)) {
                return false;
            }
            break;
        case SXML_REGISTER_NEXT_INDEX:
            if (sxml_sequence_iterator_next(&indexes, NULL, &item) != SXML_STATUS_OK) {
                return false;
            }
            if (!item.has_item) {
                pc = instruction.b;
            } else if (!next_indexed_members(inputs->array, flat.sequences, item.item, count, &members)) {
                return false;
            }
            break;
        case SXML_REGISTER_NEXT_MEMBER:
            if (!next_array_item(&members, remaining, &steps, &item)) {
                return false;
            }
            if (!item.has_item) {
                pc = instruction.b;
            }
            break;
        case SXML_REGISTER_ADD_DISTINCT:
            if (!append_new_member(plan, inputs->membership, item.item, count, seen, output)) {
                return false;
            }
            pc = instruction.b;
            break;
        case SXML_REGISTER_FINISH_DISTINCT:
            return sxml_sequence_builder_finish(output, result) == SXML_STATUS_OK &&
                   sxml_dynamic_context_charge_steps(context, steps) == SXML_STATUS_OK;
        default:
            return false;
        }
    }
    return false;
}

static size_t mark_larger_membership(sxml_register_distinct_inputs *inputs,
                                     size_t count, uint64_t *seen, size_t byte_count,
                                     uint64_t remaining) {
    uint64_t indexes;
    size_t map_size;
    if (inputs->membership.representation == 0 || !is_stored_sequence(inputs->indexes) ||
        sxml_sequence_count(inputs->indexes, NULL, &indexes) != SXML_STATUS_OK ||
        indexes < 16 || sxml_map_get_size(inputs->membership, &map_size) != SXML_STATUS_OK ||
        map_size / 8 > indexes || map_size > remaining / 8) {
        return 0;
    }
    if (sxml_map_mark_integer_keys(inputs->membership,
            (sxml_integer_key_marks){.words = seen, .key_limit = count})) {
        inputs->membership = (sxml_item){0};
    } else {
        memset(seen, 0, byte_count);
    }
    return map_size;
}

sxml_status sxml_register_distinct_plan_run(sxml_dynamic_context *context,
                                           const sxml_register_plan *plan,
                                           const sxml_register_distinct_inputs *inputs,
                                           bool *handled, sxml_sequence *result) {
    *handled = false;
    size_t count;
    uint64_t remaining;
    if (!sxml_dynamic_context_plan_budget(context, &remaining) ||
        sxml_array_get_size(inputs->array, &count) != SXML_STATUS_OK || count > 1048576) {
        return SXML_STATUS_OK;
    }

    /* The bitset represents membership of integer values 1 through count. */
    const size_t words = (count + 63) / 64;
    uint64_t local[8];
    void *memory = local;
    if (words > sizeof(local) / sizeof(*local) &&
        sxml_allocator_allocate_array(context->allocator,
            (sxml_array_allocation_request){.element_count = words, .element_size = sizeof(*local),
                .element_alignment = alignof(uint64_t)}, &memory) != SXML_STATUS_OK) {
        return SXML_STATUS_OK;
    }
    const size_t byte_count = words * sizeof(*local);
    memset(memory, 0, byte_count);
    sxml_register_distinct_inputs scan = *inputs;
    size_t initial_steps = 0;
    if (!plan->keeps_present) {
        initial_steps = mark_larger_membership(&scan, count, memory, byte_count, remaining);
    }
    sxml_sequence_builder *output = NULL;
    if (sxml_sequence_builder_create(context->allocator,
            &(sxml_sequence_builder_configuration){.item_heap = context->item_heap}, &output) ==
        SXML_STATUS_OK) {
        *handled = run_scan(context, plan, &scan, count, memory, output, initial_steps, remaining, result);
    }
    sxml_sequence_builder_destroy(output);
    if (memory != local) {
        sxml_allocator_release(context->allocator, memory);
    }
    return SXML_STATUS_OK;
}

/* Prove the complete replay-free input before taking the caller's
   reference. A failed allocation then discards private assembly state. */
static sxml_status try_append_owned(sxml_item_heap *heap,
    const sxml_register_append_inputs *inputs, uint64_t count, bool *handled, sxml_item *output) {
    sxml_item keys[32];
    if (inputs->movable_base == NULL || count == 0 || count > 4096 ||
        !sxml_item_is_atomic(inputs->value.content) ||
        !sxml_map_has_private_assembly(heap, inputs->base)) {
        return SXML_STATUS_OK;
    }
    const bool replay = count > sizeof(keys) / sizeof(*keys);
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(inputs->keys);
    for (size_t i = 0; i < count; ++i) {
        sxml_iteration_step step;
        if (sxml_sequence_iterator_next(&iterator, NULL, &step) != SXML_STATUS_OK ||
            !step.has_item || !sxml_item_is_atomic(step.item)) {
            return SXML_STATUS_OK;
        }
        if (!replay) {
            keys[i] = step.item;
        }
    }
    *inputs->movable_base = sxml_sequence_empty();
    sxml_item map = inputs->base;
    if (replay) {
        iterator = sxml_sequence_iterator_start(inputs->keys);
    }
    for (size_t i = 0; i < count; ++i) {
        sxml_item key;
        if (replay) {
            sxml_iteration_step step;
            const sxml_status status = sxml_sequence_iterator_next(&iterator, NULL, &step);
            if (status != SXML_STATUS_OK || !step.has_item) {
                sxml_item_release(map);
                return status != SXML_STATUS_OK ? status : SXML_STATUS_INVALID_ARGUMENT;
            }
            key = step.item;
        } else {
            key = keys[i];
        }
        const sxml_status status = sxml_map_assembly_put(heap, &map, key, inputs->value, true);
        if (status != SXML_STATUS_OK) {
            sxml_item_release(map);
            return status;
        }
    }
    *output = map;
    *handled = true;
    return SXML_STATUS_OK;
}

sxml_status sxml_register_append_plan_run(sxml_dynamic_context *context,
                                          const sxml_register_append_inputs *inputs,
                                          bool *handled, sxml_sequence *result) {
    *handled = false;
    uint64_t count;
    uint64_t remaining;
    if (!sxml_dynamic_context_plan_budget(context, &remaining) ||
        !is_stored_sequence(inputs->keys) ||
        sxml_sequence_count(inputs->keys, NULL, &count) != SXML_STATUS_OK ||
        count > remaining / 32 || (uint64_t)(size_t)count != count) {
        return SXML_STATUS_OK;
    }
    sxml_item map;
    sxml_status status = try_append_owned(context->item_heap, inputs, count, handled, &map);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!*handled) {
        status = sxml_map_append_keys(context->item_heap,
            &(sxml_map_key_append){.base = inputs->base, .keys = inputs->keys, .key_count = (size_t)count,
                                  .value = inputs->value}, &map);
        if (status != SXML_STATUS_OK) {
            return SXML_STATUS_OK;
        }
    }
    const sxml_status charged = sxml_dynamic_context_charge_steps(context, count * 8);
    if (charged != SXML_STATUS_OK) {
        sxml_item_release(map);
        return charged;
    }
    *handled = true;
    *result = sxml_sequence_from_item(map);
    return SXML_STATUS_OK;
}

static bool add_length(uint64_t length, sxml_register_reduction reduction, uint64_t *total) {
    if (reduction != SXML_REGISTER_COUNT) {
        *total |= length != 0;
        return true;
    }
    if (length > INT64_MAX - *total) {
        return false;
    }
    *total += length;
    return true;
}

static bool add_stored_length(sxml_sequence sequence, sxml_register_reduction reduction,
                               uint64_t *total) {
    uint64_t length;
    return sxml_sequence_read_stored_count(sequence, &length) && add_length(length, reduction, total);
}

static bool count_array_items(sxml_item array, sxml_register_reduction reduction, uint64_t *total) {
    size_t index = 0;
    sxml_array_piece piece;
    while (sxml_array_read_piece(array, index, &piece)) {
        const size_t count = piece.items.member_count;
        if (piece.members == NULL) {
            if (!add_length(count, reduction, total)) {
                return false;
            }
        } else {
            for (size_t i = 0; i < count; ++i) {
                if (!add_stored_length(piece.members[i], reduction, total)) {
                    return false;
                }
            }
        }
        index += count;
    }
    return true;
}

sxml_status sxml_register_cardinality_plan_run(sxml_dynamic_context *context,
                                               const sxml_register_plan *plan, sxml_item collection,
                                               bool *handled, sxml_sequence *result) {
    *handled = false;
    uint64_t remaining;
    if (!sxml_dynamic_context_plan_budget(context, &remaining)) {
        return SXML_STATUS_OK;
    }
    const bool scans_array = plan->cardinality_source == SXML_REGISTER_CARDINALITY_ARRAY_ITEMS ||
        (plan->cardinality_source == SXML_REGISTER_CARDINALITY_LOOKUP_ITEMS &&
         collection.representation == SXML_ITEM_REPRESENTATION_ARRAY_CELL);
    const bool reads_count = plan->cardinality_source == SXML_REGISTER_CARDINALITY_MAP_ENTRIES;
    size_t entry_count;
    const sxml_status size_status = scans_array ? sxml_array_get_size(collection, &entry_count)
                                               : sxml_map_get_size(collection, &entry_count);
    if (size_status != SXML_STATUS_OK || (!reads_count && entry_count > remaining / 8)) {
        return SXML_STATUS_OK;
    }
#if SIZE_MAX > INT64_MAX
    if (reads_count && entry_count > INT64_MAX) {
        return SXML_STATUS_OK;
    }
#endif
    uint64_t total = 0;
    if (reads_count) {
        total = entry_count;
    } else if (scans_array) {
        if (!count_array_items(collection, plan->reduction, &total)) {
            return SXML_STATUS_OK;
        }
    } else {
        sxml_map_entry_cursor cursor;
        if (sxml_map_entry_cursor_start(collection, &cursor) != SXML_STATUS_OK) {
            return SXML_STATUS_OK;
        }
        for (size_t i = 0; i < entry_count; ++i) {
            sxml_map_entry_step step;
            if (sxml_map_entry_cursor_next(&cursor, &step) != SXML_STATUS_OK || !step.has_entry ||
                !add_stored_length(step.entry.value, plan->reduction, &total)) {
                return SXML_STATUS_OK;
            }
        }
    }
    const sxml_status status = sxml_dynamic_context_charge_steps(context, reads_count ? 0 : entry_count);
    if (status == SXML_STATUS_OK) {
        const sxml_item item = plan->reduction == SXML_REGISTER_COUNT
            ? sxml_atomic_item_from_integer((int64_t)total)
            : (total != 0) == (plan->reduction == SXML_REGISTER_EXISTS)
                ? sxml_atomic_item_true() : sxml_atomic_item_false();
        *result = sxml_sequence_from_item(item);
        *handled = true;
    }
    return status;
}
