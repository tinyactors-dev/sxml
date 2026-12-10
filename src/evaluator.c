/*
 * The evaluator (src/evaluator_internal.h; D38, D46, D55, D71, D75): the
 * dynamic context, the explicit-stack machine that walks the IR, and the
 * expressions it evaluates.
 *
 * Golden file: src/memory.c (lifecycle, failure paths), with the explicit
 * stacks of src/xpath_lower.c's successors (D71).
 *
 * Specification: XPath 4.0, section 2.2.2 (dynamic context, focus,
 * XPDY0002), section 3 (types, coercion), section 4 (expressions: 4.4
 * filter expressions, 4.5 function calls and inline functions, 4.6 paths,
 * 4.7 maps and arrays, 4.8 sequence expressions, 4.9 arithmetic, 4.10
 * string concatenation, 4.11 comparisons, 4.14 conditionals, 4.15
 * quantified expressions, 4.16 instance of and treat, 4.17 cast, 4.18
 * simple map). The machine is described in src/evaluator_internal.h.
 */
#include "register_plan_internal.h"
#include "scalar_plan_internal.h"
#include "cast_internal.h"
#include "collation_internal.h"
#include "decimal_internal.h"
#include "evaluator_internal.h"
#include "evaluator_machine_internal.h"
#include "function_library_core_internal.h"
#include "memory_internal.h"
#include "operator_internal.h"
#include "tree_internal.h"
#include "xdm_internal.h"
#include "xdm_map_internal.h"

#include <math.h>
#include <stdalign.h>
#include <string.h>

/* ------------------------------------------------------------- Errors */

static const sxml_static_error sxml_absent_variable_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPDY0002"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The focus or a variable of the dynamic context is absent (XPath 4.0, "
        "section 2.2.2)"),
};

static const sxml_static_error sxml_circular_variable_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0054"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A global variable depends on itself (XQuery 4.0, section 5.16)"),
};

static const sxml_static_error sxml_circular_xslt_variable_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTDE0640"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A global variable depends on itself (XSLT 4.0, section 9.11)"),
};

static const sxml_static_error sxml_path_operand_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "An operand on the left of \"/\" is not a node (XPath 4.0, section "
        "4.7.3: XPTY0004, formerly XPTY0019)"),
};

static const sxml_static_error sxml_treat_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPDY0050"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The value of a treat expression does not match its type (XPath 4.0, "
        "section 4.16.6)"),
};

static const sxml_static_error sxml_single_function_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A dynamic function call needs exactly one function item (XPath 4.0, "
        "section 4.5.3)"),
};

static const sxml_static_error sxml_wrong_arity_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A function item is called with a number of arguments other than its "
        "arity (XPath 4.0, section 4.5.3)"),
};

static const sxml_static_error sxml_lookup_operand_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A lookup is applied to an item that is not a map or an array (XPath "
        "4.0, section 4.7.3)"),
};

static const sxml_static_error sxml_array_key_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "An array lookup key is not an xs:integer (XPath 4.0, section "
        "4.7.3)"),
};

static const sxml_static_error sxml_record_lookup_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A lookup of a record uses a key that names no field of its record type (XPath 4.0, "
        "section 4.15.3.1)"),
};

static const sxml_static_error sxml_array_bounds_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FOAY0001"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Array index out of bounds (F&O 4.0, array:get)"),
};

static const sxml_static_error sxml_map_key_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A map constructor key is not exactly one atomic item (XPath 4.0, "
        "section 4.7.1)"),
};

static const sxml_static_error sxml_map_merge_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A map constructor entry without a value is not a map or a JNode of "
        "maps (XPath 4.0, section 4.15.1.1)"),
};

static const sxml_static_error sxml_range_operand_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "An operand of \"to\" is not an xs:integer (XPath 4.0, section "
        "4.8.2)"),
};

static const sxml_static_error sxml_range_overflow_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FOAR0002"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A range bound is beyond the integers sxml can count (XPath 4.0, "
        "section 4.8.2)"),
};

static const sxml_static_error sxml_sort_key_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A sort key has more than one item (XQuery 4.0, \"order by\")"),
};

/* ---------------------------------------------------------------- Tasks */

/* The task types are in src/evaluator_machine_internal.h (D101). */

/* ------------------------------------------------------------- Growth */

sxml_status sxml_evaluator_grow(sxml_allocator allocator,
                                const sxml_evaluator_growth *growth) {
    const size_t capacity = *growth->element_capacity;
    if (growth->required_count <= capacity) {
        return SXML_STATUS_OK;
    }
    size_t new_capacity = capacity < 8 ? 8 : capacity;
    while (new_capacity < growth->required_count) {
        if (new_capacity > SIZE_MAX / 2) {
            return SXML_STATUS_ARITHMETIC_OVERFLOW;
        }
        new_capacity *= 2;
    }
    size_t byte_count = 0;
    sxml_status status =
        sxml_size_multiply(new_capacity, growth->element_byte_count, &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = growth->alignment},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (*growth->elements != NULL) {
        if (growth->element_count > 0) {
            memcpy(memory, *growth->elements,
                   growth->element_count * growth->element_byte_count);
        }
        sxml_allocator_release(allocator, *growth->elements);
    }
    *growth->elements = memory;
    *growth->element_capacity = new_capacity;
    return SXML_STATUS_OK;
}

/* ---------------------------------------------------- Dynamic context */

sxml_status sxml_dynamic_context_memory_requirements(
    const sxml_evaluator_configuration *configuration,
    sxml_memory_requirements *requirements) {
    if (configuration == NULL || configuration->item_heap == NULL ||
        sxml_allocator_is_null(configuration->allocator)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *requirements = (sxml_memory_requirements){
        .byte_count = sizeof(sxml_dynamic_context),
        .alignment = alignof(sxml_dynamic_context)};
    return SXML_STATUS_OK;
}

sxml_status sxml_dynamic_context_initialize(
    sxml_memory_view memory, const sxml_evaluator_configuration *configuration,
    sxml_dynamic_context **dynamic_context) {
    sxml_memory_requirements requirements;
    sxml_status status =
        sxml_dynamic_context_memory_requirements(configuration, &requirements);
    if (status == SXML_STATUS_OK) {
        status = sxml_memory_view_check_requirements(memory, requirements);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *placement = memory.bytes;
    sxml_dynamic_context *context = placement;
    *context = (sxml_dynamic_context){
        .item_heap = configuration->item_heap,
        .allocator = configuration->allocator,
        .creating_allocator = {.state = NULL, .operations = NULL},
        .document_loader = configuration->document_loader,
        .clock = configuration->clock,
        .function_table = configuration->function_table,
        .has_clock_reading = false,
        .evaluation_depth = 0,
        .maximum_evaluation_depth =
            configuration->maximum_evaluation_depth == 0
                ? SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH
                : configuration->maximum_evaluation_depth,
        .maximum_frame_slot_count = configuration->maximum_frame_slot_count,
        .evaluation_step_count = 0,
        .maximum_evaluation_step_count = configuration->maximum_evaluation_step_count,
        .frame_stack = {.slots = NULL, .slot_count_in_use = 0, .slot_capacity = 0},
        .task_stack = {.tasks = NULL, .task_count = 0, .task_capacity = 0},
        .is_running = false,
        .has_task_value = false,
        .task_value = sxml_sequence_empty(),
        .caught_status = SXML_STATUS_OK,
        .unit = NULL,
        .global_tables = NULL,
        .global_table_count = 0,
        .global_table_capacity = 0,
        .update_implementation = sxml_sequence_empty(),
        .error_record = NULL,
        .static_base_uri = {.bytes = NULL, .byte_count = 0},
        .current_mode = {.value = 0},
        .current_template_rule_index = 0,
        .memo_entries = NULL,
        .memo_entry_count = 0,
        .memo_entry_capacity = 0,
        .memo_index = NULL,
        .memo_index_capacity = 0,
    };
    *dynamic_context = context;
    return SXML_STATUS_OK;
}

/* Releases every entry of the evaluation memo and its array. */
static void sxml_release_memo(sxml_dynamic_context *context) {
    sxml_scalar_loop_cache_release(context);
    for (size_t entry_index = 0; entry_index < context->memo_entry_count; entry_index += 1) {
        sxml_item_release(context->memo_entries[entry_index].key.subject);
        sxml_sequence_release(context->memo_entries[entry_index].value);
    }
    if (context->memo_entries != NULL) {
        sxml_allocator_release(context->allocator, context->memo_entries);
    }
    context->memo_entries = NULL;
    context->memo_entry_count = 0;
    context->memo_entry_capacity = 0;
    if (context->memo_index != NULL) {
        sxml_allocator_release(context->allocator, context->memo_index);
    }
    context->memo_index = NULL;
    context->memo_index_capacity = 0;
}

/* One item: the same representation and payload (a function item, map or
   array by identity). */
static bool sxml_memo_items_are_identical(sxml_item first, sxml_item second) {
    return first.representation == second.representation && first.flags == second.flags &&
           first.namespace_number == second.namespace_number &&
           first.type_or_node_index == second.type_or_node_index &&
           first.payload.bits == second.payload.bits;
}

/* Two items of a memo subject, or of the members of subject arrays: one
   item, the same node, or atomic-equal atomic items of one type. */
static bool sxml_memo_items_are_same(sxml_item first, sxml_item second) {
    const sxml_item_kind kind = sxml_item_get_kind(first);
    if (kind != sxml_item_get_kind(second)) {
        return false;
    }
    switch (kind) {
    case SXML_ITEM_KIND_ATOMIC:
        return sxml_item_get_type_annotation(first).index ==
                   sxml_item_get_type_annotation(second).index &&
               sxml_atomic_item_is_atomic_equal(first, second);
    case SXML_ITEM_KIND_NODE:
    case SXML_ITEM_KIND_JSON_NODE:
        return sxml_generic_node_is_same_node(
            (sxml_item_pair){.first = first, .second = second});
    case SXML_ITEM_KIND_FUNCTION:
    case SXML_ITEM_KIND_MAP:
    case SXML_ITEM_KIND_ARRAY:
        break;
    }
    return sxml_memo_items_are_identical(first, second);
}

/* Consistent with sxml_memo_items_are_same: equal for the same item. */
static uint64_t sxml_memo_item_hash(sxml_item item) {
    switch (sxml_item_get_kind(item)) {
    case SXML_ITEM_KIND_ATOMIC:
        return sxml_atomic_item_hash(item);
    case SXML_ITEM_KIND_NODE:
        /* An XTree node is its tree and node number (D39). */
        return ((uint64_t)item.type_or_node_index * 0x9E3779B97F4A7C15U) ^ item.payload.bits ^
               ((uint64_t)item.namespace_number << 48U);
    case SXML_ITEM_KIND_JSON_NODE:
        return (uint64_t)item.representation;
    case SXML_ITEM_KIND_FUNCTION:
    case SXML_ITEM_KIND_MAP:
    case SXML_ITEM_KIND_ARRAY:
        break;
    }
    return item.payload.bits ^ (uint64_t)item.type_or_node_index;
}

/* The items of one array member, or false when it cannot be read. */
typedef struct sxml_memo_member {
    sxml_sequence sequence;
    uint64_t item_count;
} sxml_memo_member;

static bool sxml_memo_read_member(sxml_item array, size_t member_index,
                                  sxml_memo_member *member) {
    return sxml_array_get_member(array, member_index, &member->sequence) == SXML_STATUS_OK &&
           sxml_sequence_count(member->sequence, NULL, &member->item_count) == SXML_STATUS_OK;
}

static bool sxml_memo_item_at(sxml_sequence sequence, uint64_t item_index, sxml_item *item) {
    return sxml_sequence_get_item(
               sequence, (sxml_item_request){.item_index = item_index, .error_record = NULL},
               item) == SXML_STATUS_OK;
}

/* Two arrays whose members have the same items, pairwise. */
static bool sxml_memo_arrays_are_same(sxml_item first, sxml_item second) {
    size_t first_count = 0;
    size_t second_count = 0;
    if (sxml_array_get_size(first, &first_count) != SXML_STATUS_OK ||
        sxml_array_get_size(second, &second_count) != SXML_STATUS_OK ||
        first_count != second_count) {
        return false;
    }
    for (size_t member_index = 0; member_index < first_count; member_index += 1) {
        sxml_memo_member first_member = {.item_count = 0};
        sxml_memo_member second_member = {.item_count = 0};
        if (!sxml_memo_read_member(first, member_index, &first_member) ||
            !sxml_memo_read_member(second, member_index, &second_member) ||
            first_member.item_count != second_member.item_count) {
            return false;
        }
        for (uint64_t item_index = 0; item_index < first_member.item_count; item_index += 1) {
            sxml_item first_item = {.representation = 0};
            sxml_item second_item = {.representation = 0};
            if (!sxml_memo_item_at(first_member.sequence, item_index, &first_item) ||
                !sxml_memo_item_at(second_member.sequence, item_index, &second_item) ||
                !sxml_memo_items_are_same(first_item, second_item)) {
                return false;
            }
        }
    }
    return true;
}

static uint64_t sxml_memo_subject_hash(sxml_item subject) {
    if (sxml_item_get_kind(subject) != SXML_ITEM_KIND_ARRAY) {
        return sxml_memo_item_hash(subject);
    }
    size_t member_count = 0;
    uint64_t hash = 0x9E3779B97F4A7C15U;
    if (sxml_array_get_size(subject, &member_count) != SXML_STATUS_OK) {
        return hash;
    }
    for (size_t member_index = 0; member_index < member_count; member_index += 1) {
        sxml_memo_member member = {.item_count = 0};
        if (!sxml_memo_read_member(subject, member_index, &member)) {
            return hash;
        }
        hash = (hash ^ member.item_count) * 0x100000001B3U;
        for (uint64_t item_index = 0; item_index < member.item_count; item_index += 1) {
            sxml_item item = {.representation = 0};
            if (sxml_memo_item_at(member.sequence, item_index, &item)) {
                hash = (hash ^ sxml_memo_item_hash(item)) * 0x100000001B3U;
            }
        }
    }
    return hash;
}

static uint64_t sxml_memo_key_hash(const sxml_evaluation_memo_key *key) {
    uint64_t hash = (uint64_t)(uintptr_t)key->computation * 0x9E3779B97F4A7C15U;
    hash = (hash ^ key->computation_number) * 0x100000001B3U;
    return (hash ^ sxml_memo_subject_hash(key->subject)) * 0x100000001B3U;
}

static bool sxml_memo_keys_are_equal(const sxml_evaluation_memo_key *first,
                                     const sxml_evaluation_memo_key *second) {
    if (first->computation != second->computation ||
        first->computation_number != second->computation_number) {
        return false;
    }
    if (sxml_item_get_kind(first->subject) == SXML_ITEM_KIND_ARRAY &&
        sxml_item_get_kind(second->subject) == SXML_ITEM_KIND_ARRAY) {
        return sxml_memo_arrays_are_same(first->subject, second->subject);
    }
    return sxml_memo_items_are_same(first->subject, second->subject);
}

/* The place of key in the index: its entry's, or the free one where it
   would go. */
typedef struct sxml_memo_place {
    size_t place_index;
    bool is_found;
} sxml_memo_place;

static sxml_memo_place sxml_memo_find_place(const sxml_dynamic_context *dynamic_context,
                                            const sxml_evaluation_memo_key *key) {
    const size_t mask = dynamic_context->memo_index_capacity - 1;
    size_t place_index = (size_t)sxml_memo_key_hash(key) & mask;
    for (;;) {
        const size_t entry_number = dynamic_context->memo_index[place_index];
        if (entry_number == 0) {
            return (sxml_memo_place){.place_index = place_index, .is_found = false};
        }
        if (sxml_memo_keys_are_equal(&dynamic_context->memo_entries[entry_number - 1].key, key)) {
            return (sxml_memo_place){.place_index = place_index, .is_found = true};
        }
        place_index = (place_index + 1) & mask;
    }
}

bool sxml_dynamic_context_find_memo(const sxml_dynamic_context *dynamic_context,
                                    const sxml_evaluation_memo_key *key, sxml_sequence *value) {
    if (dynamic_context->memo_index_capacity == 0) {
        return false;
    }
    const sxml_memo_place place = sxml_memo_find_place(dynamic_context, key);
    if (!place.is_found) {
        return false;
    }
    *value = dynamic_context
                 ->memo_entries[dynamic_context->memo_index[place.place_index] - 1]
                 .value;
    return true;
}

/* Makes room for one more entry: the entry array and an index at least
   twice as large, rebuilt when it grows. */
static sxml_status sxml_memo_reserve(sxml_dynamic_context *dynamic_context) {
    if (dynamic_context->memo_entry_count == dynamic_context->memo_entry_capacity) {
        const size_t capacity =
            dynamic_context->memo_entry_capacity == 0 ? 8 : dynamic_context->memo_entry_capacity * 2;
        size_t byte_count = 0;
        sxml_status status =
            sxml_size_multiply(capacity, sizeof(sxml_evaluation_memo_entry), &byte_count);
        void *memory = NULL;
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                dynamic_context->allocator,
                (sxml_allocation_request){.byte_count = byte_count,
                                          .alignment = alignof(sxml_evaluation_memo_entry)},
                &memory);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (dynamic_context->memo_entry_count > 0) {
            memcpy(memory, dynamic_context->memo_entries,
                   dynamic_context->memo_entry_count * sizeof(sxml_evaluation_memo_entry));
            sxml_allocator_release(dynamic_context->allocator, dynamic_context->memo_entries);
        }
        dynamic_context->memo_entries = memory;
        dynamic_context->memo_entry_capacity = capacity;
    }
    if ((dynamic_context->memo_entry_count + 1) * 2 <= dynamic_context->memo_index_capacity) {
        return SXML_STATUS_OK;
    }
    const size_t index_capacity =
        dynamic_context->memo_index_capacity == 0 ? 16 : dynamic_context->memo_index_capacity * 2;
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(index_capacity, sizeof(size_t), &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            dynamic_context->allocator,
            (sxml_allocation_request){.byte_count = byte_count, .alignment = alignof(size_t)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memset(memory, 0, byte_count);
    if (dynamic_context->memo_index != NULL) {
        sxml_allocator_release(dynamic_context->allocator, dynamic_context->memo_index);
    }
    dynamic_context->memo_index = memory;
    dynamic_context->memo_index_capacity = index_capacity;
    for (size_t entry_index = 0; entry_index < dynamic_context->memo_entry_count;
         entry_index += 1) {
        const sxml_memo_place place = sxml_memo_find_place(
            dynamic_context, &dynamic_context->memo_entries[entry_index].key);
        dynamic_context->memo_index[place.place_index] = entry_index + 1;
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_dynamic_context_store_memo(sxml_dynamic_context *dynamic_context,
                                            const sxml_evaluation_memo_entry *entry) {
    if (dynamic_context->memo_index_capacity > 0) {
        const sxml_memo_place place = sxml_memo_find_place(dynamic_context, &entry->key);
        if (place.is_found) {
            sxml_evaluation_memo_entry *stored =
                &dynamic_context->memo_entries[dynamic_context->memo_index[place.place_index] - 1];
            sxml_sequence_retain(entry->value);
            sxml_sequence_release(stored->value);
            stored->value = entry->value;
            return SXML_STATUS_OK;
        }
    }
    const sxml_status status = sxml_memo_reserve(dynamic_context);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_memo_place place = sxml_memo_find_place(dynamic_context, &entry->key);
    sxml_item_retain(entry->key.subject);
    sxml_sequence_retain(entry->value);
    dynamic_context->memo_entries[dynamic_context->memo_entry_count] = *entry;
    dynamic_context->memo_entry_count += 1;
    dynamic_context->memo_index[place.place_index] = dynamic_context->memo_entry_count;
    return SXML_STATUS_OK;
}

void sxml_dynamic_context_finalize(sxml_dynamic_context *dynamic_context) {
    if (dynamic_context == NULL) {
        return;
    }
    sxml_release_memo(dynamic_context);
    if (dynamic_context->frame_stack.slots != NULL) {
        sxml_allocator_release(dynamic_context->allocator,
                               dynamic_context->frame_stack.slots);
    }
    if (dynamic_context->frame_stack.written_slots != NULL) {
        sxml_allocator_release(dynamic_context->allocator, dynamic_context->frame_stack.written_slots);
    }
    if (dynamic_context->task_stack.tasks != NULL) {
        sxml_allocator_release(dynamic_context->allocator,
                               dynamic_context->task_stack.tasks);
    }
    dynamic_context->frame_stack = (sxml_evaluator_frame_stack){0};
    dynamic_context->task_stack =
        (sxml_evaluator_task_stack){.tasks = NULL, .task_count = 0, .task_capacity = 0};
}

sxml_status sxml_dynamic_context_create(
    sxml_allocator allocator, const sxml_evaluator_configuration *configuration,
    sxml_dynamic_context **dynamic_context) {
    sxml_memory_requirements requirements;
    sxml_status status =
        sxml_dynamic_context_memory_requirements(configuration, &requirements);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = requirements.byte_count,
                                      .alignment = requirements.alignment},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_dynamic_context *context = NULL;
    status = sxml_dynamic_context_initialize(
        (sxml_memory_view){.bytes = memory, .byte_count = requirements.byte_count},
        configuration, &context);
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, memory);
        return status;
    }
    context->creating_allocator = allocator;
    *dynamic_context = context;
    return SXML_STATUS_OK;
}

void sxml_dynamic_context_destroy(sxml_dynamic_context *dynamic_context) {
    if (dynamic_context == NULL) {
        return;
    }
    const sxml_allocator allocator = dynamic_context->creating_allocator;
    sxml_dynamic_context_finalize(dynamic_context);
    sxml_allocator_release(allocator, dynamic_context);
}

sxml_status sxml_dynamic_context_read_clock(sxml_dynamic_context *dynamic_context,
                                            sxml_clock_reading *reading) {
    if (!dynamic_context->has_clock_reading) {
        if (dynamic_context->clock.operations == NULL ||
            dynamic_context->clock.operations->read == NULL) {
            /* The null clock (D51). */
            return SXML_STATUS_UNSUPPORTED_FEATURE;
        }
        /* sxml_clock_read checks the reading against its contract
           (include/sxml/processor.h). */
        sxml_clock_reading clock_reading;
        sxml_status status = sxml_clock_read(dynamic_context->clock, &clock_reading);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        dynamic_context->clock_reading = clock_reading;
        dynamic_context->has_clock_reading = true;
    }
    *reading = dynamic_context->clock_reading;
    return SXML_STATUS_OK;
}

sxml_status sxml_dynamic_context_charge_steps(sxml_dynamic_context *dynamic_context,
                                              uint64_t step_count) {
    const uint64_t maximum = dynamic_context->maximum_evaluation_step_count;
    if (maximum == 0) {
        return SXML_STATUS_OK;
    }
    if (step_count > maximum - dynamic_context->evaluation_step_count) {
        dynamic_context->evaluation_step_count = maximum;
        if (dynamic_context->error_record != NULL) {
            dynamic_context->error_record->diagnostic.description = SXML_BYTE_VIEW_FROM_LITERAL(
                "the evaluation took more steps than maximum_evaluation_step_count allows");
        }
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    dynamic_context->evaluation_step_count += step_count;
    return SXML_STATUS_OK;
}

void sxml_dynamic_context_grant_steps(sxml_dynamic_context *dynamic_context,
                                      uint64_t step_count) {
    /* The steps taken so far, less the grant, never below none: the
       bound then holds for the steps beyond what the input granted. */
    dynamic_context->evaluation_step_count =
        step_count > dynamic_context->evaluation_step_count
            ? 0
            : dynamic_context->evaluation_step_count - step_count;
}

/* The module the expression of task names (a STATIC_CALL's or a node
   constructor's module_number), else its function's; 0 for none. */
static uint32_t sxml_task_module_number(const sxml_evaluator_task *task) {
    const sxml_ir_unit *unit = task->function->unit;
    const sxml_ir_expression *expression = sxml_ir_unit_get_expression(unit, task->expression);
    const sxml_ir_expression_kind kind = expression->expression_kind;
    uint32_t module_number = 0;
    if (kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL) {
        module_number = expression->static_call.module_number;
    } else if ((kind >= SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR &&
                kind <= SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR) ||
               kind == SXML_IR_EXPRESSION_KIND_SHALLOW_COPY) {
        module_number = expression->node_construction.module_number;
    }
    if (module_number == 0 || module_number >= unit->module_count) {
        module_number = task->function->module_number;
    }
    return module_number < unit->module_count ? module_number : 0;
}

/* The innermost task that runs IR, and the module it reads (NULL for its
   unit's own static context). */
typedef struct sxml_lexical_context {
    /* False when no task runs IR (a call from outside an evaluation). */
    bool is_found;
    const sxml_ir_unit *unit;
    const sxml_ir_module *module;
} sxml_lexical_context;

static sxml_lexical_context sxml_find_lexical_context(
    const sxml_dynamic_context *dynamic_context) {
    /* The static context of a function is that of its definition (XPath
       4.0, section 2.2.1): the unit of the innermost task that runs IR
       says, so a function item called after its own evaluation ended, or
       passed to another expression, keeps its own (D91). A call from
       outside an evaluation has no function; the tasks below it may. */
    const sxml_evaluator_task_stack *stack = &dynamic_context->task_stack;
    for (size_t task_count = stack->task_count; task_count > 0; task_count -= 1) {
        const sxml_evaluator_task *task = &stack->tasks[task_count - 1];
        if (task->function != NULL && task->function->unit != NULL) {
            const sxml_ir_unit *unit = task->function->unit;
            const uint32_t module_number = sxml_task_module_number(task);
            return (sxml_lexical_context){
                .is_found = true,
                .unit = unit,
                .module = module_number != 0 ? &unit->modules[module_number] : NULL};
        }
    }
    return (sxml_lexical_context){.is_found = false, .unit = dynamic_context->unit, .module = NULL};
}

sxml_status sxml_evaluator_make_run_time_closure(sxml_dynamic_context *dynamic_context,
                                                 const sxml_run_time_closure_request *request,
                                                 sxml_item *item) {
    /* The place: the innermost task that runs IR, as
       sxml_find_lexical_context finds it (glossary `run_time_closure`). */
    const sxml_evaluator_task *place = NULL;
    const sxml_evaluator_task_stack *stack = &dynamic_context->task_stack;
    for (size_t task_count = stack->task_count; task_count > 0 && place == NULL;
         task_count -= 1) {
        const sxml_evaluator_task *task = &stack->tasks[task_count - 1];
        if (task->function != NULL && task->function->unit != NULL) {
            place = task;
        }
    }
    sxml_function_item_description description;
    sxml_status status = sxml_function_item_describe(request->function_item, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (place == NULL) {
        sxml_item_retain(request->function_item);
        *item = request->function_item;
        return SXML_STATUS_OK;
    }
    /* The focus is kept only for a row that takes it (glossary
       `caller_focus`). */
    const bool keeps_focus =
        request->caller_focus != NULL &&
        description.body.operations == &sxml_native_function_body_operations &&
        (((const sxml_native_function *)description.body.state)->properties &
         SXML_NATIVE_FUNCTION_TAKES_CALLER_FOCUS) != 0;
    sxml_sequence captured[5] = {
        sxml_sequence_from_item(request->function_item),
        sxml_sequence_from_item(sxml_atomic_item_from_integer((int64_t)place->expression.value)),
        sxml_sequence_empty(), sxml_sequence_empty(), sxml_sequence_empty()};
    for (size_t part_index = 0; keeps_focus && part_index < 3; part_index += 1) {
        captured[2 + part_index] = request->caller_focus[part_index];
    }
    return sxml_function_item_make(
        dynamic_context->item_heap,
        &(sxml_function_item_request){
            .function_name = description.function_name,
            .signature = description.signature,
            .function_annotations = description.function_annotations,
            .captured_values = {.sequences = captured, .sequence_count = keeps_focus ? 5U : 2U},
            .body = {.state = (void *)place->function,
                     .operations = &sxml_evaluator_run_time_closure_body_operations}},
        item);
}

sxml_byte_view sxml_dynamic_context_get_static_base_uri(
    const sxml_dynamic_context *dynamic_context) {
    const sxml_lexical_context lexical = sxml_find_lexical_context(dynamic_context);
    if (lexical.module != NULL) {
        /* A library module's function (D148), or an XSLT element's (D163). */
        return lexical.module->static_base_uri;
    }
    if (lexical.is_found && lexical.unit->has_static_base_uri) {
        return lexical.unit->static_base_uri;
    }
    return dynamic_context->static_base_uri;
}

const sxml_ir_static_context *sxml_dynamic_context_get_static_context(
    const sxml_dynamic_context *dynamic_context) {
    const sxml_lexical_context lexical = sxml_find_lexical_context(dynamic_context);
    if (lexical.module != NULL && lexical.module->has_static_context) {
        return &lexical.module->static_context;
    }
    return lexical.unit == NULL ? NULL : &lexical.unit->static_context;
}

sxml_namespace_binding_view sxml_dynamic_context_get_static_namespaces(
    const sxml_dynamic_context *dynamic_context) {
    /* A native function an XQuery static call runs reads the namespaces
       of the call's place (sxml_ir_static_call.namespace_bindings). */
    const sxml_evaluator_task_stack *stack = &dynamic_context->task_stack;
    for (size_t task_count = stack->task_count; task_count > 0; task_count -= 1) {
        const sxml_evaluator_task *task = &stack->tasks[task_count - 1];
        if (task->function == NULL || task->function->unit == NULL) {
            continue;
        }
        const sxml_ir_expression *expression =
            sxml_ir_unit_get_expression(task->function->unit, task->expression);
        if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL &&
            expression->static_call.namespace_bindings.namespace_binding_count != 0) {
            return sxml_ir_unit_get_namespace_bindings(task->function->unit,
                                                       expression->static_call.namespace_bindings);
        }
        break;
    }
    const sxml_lexical_context lexical = sxml_find_lexical_context(dynamic_context);
    if (lexical.module != NULL && lexical.module->has_static_namespaces) {
        return lexical.module->static_namespaces;
    }
    return lexical.unit == NULL ? (sxml_namespace_binding_view){.namespace_bindings = NULL,
                                                                .namespace_binding_count = 0}
                                : sxml_ir_unit_get_static_namespaces(lexical.unit);
}

const sxml_ir_unit *sxml_dynamic_context_get_running_unit(
    const sxml_dynamic_context *dynamic_context) {
    /* As sxml_dynamic_context_get_static_base_uri: the definition's static
       context (XPath 4.0, section 2.2.1). */
    const sxml_evaluator_task_stack *stack = &dynamic_context->task_stack;
    for (size_t task_count = stack->task_count; task_count > 0; task_count -= 1) {
        const sxml_ir_function *function = stack->tasks[task_count - 1].function;
        if (function != NULL && function->unit != NULL) {
            return function->unit;
        }
    }
    return dynamic_context->unit;
}

const struct sxml_unit_evaluation_extension *sxml_dynamic_context_get_unit_extension(
    const sxml_dynamic_context *dynamic_context) {
    if (dynamic_context == NULL) {
        return NULL;
    }
    const sxml_ir_unit *unit = sxml_dynamic_context_get_running_unit(dynamic_context);
    for (size_t table_index = 0; unit != NULL && table_index < dynamic_context->global_table_count;
         table_index += 1) {
        if (dynamic_context->global_tables[table_index].unit == unit) {
            return dynamic_context->global_tables[table_index].extension;
        }
    }
    return NULL;
}

void sxml_dynamic_context_drop_unit_extension(
    sxml_dynamic_context *dynamic_context,
    const struct sxml_unit_evaluation_extension *extension) {
    for (size_t table_index = 0; extension != NULL && table_index < dynamic_context->global_table_count;
         table_index += 1) {
        if (dynamic_context->global_tables[table_index].extension == extension) {
            dynamic_context->global_tables[table_index].extension = NULL;
        }
    }
}

sxml_status sxml_dynamic_context_read_implicit_timezone(
    sxml_dynamic_context *dynamic_context, int16_t *offset_minutes) {
    if (!dynamic_context->has_clock_reading &&
        (dynamic_context->clock.operations == NULL ||
         dynamic_context->clock.operations->read == NULL)) {
        *offset_minutes = 0;
        return SXML_STATUS_OK;
    }
    sxml_clock_reading reading;
    sxml_status status = sxml_dynamic_context_read_clock(dynamic_context, &reading);
    if (status == SXML_STATUS_OK) {
        *offset_minutes = reading.implicit_timezone_offset_minutes;
    }
    return status;
}

static const sxml_static_error sxml_document_unavailable_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0002"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "No document is available for the URI (F&O 4.0, fn:doc)"),
};

static const sxml_static_error sxml_document_unparsable_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0006"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "No document can be parsed here (F&O 4.0, fn:parse-xml)"),
};

static const sxml_static_error sxml_untrusted_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0016"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "External resources are not available to an untrusted call (F&O 4.0, "
        "fn:load-xquery-module)"),
};

sxml_status sxml_dynamic_context_check_trust(const sxml_dynamic_context *dynamic_context,
                                             sxml_error_record *error_record) {
    const sxml_ir_unit *unit = sxml_dynamic_context_get_running_unit(dynamic_context);
    if (unit != NULL && unit->is_untrusted) {
        return sxml_error_record_report(error_record, &sxml_untrusted_error);
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_dynamic_context_load_document(
    sxml_dynamic_context *dynamic_context, const sxml_document_request *request,
    sxml_item *document_node) {
    const sxml_status trust = sxml_dynamic_context_check_trust(dynamic_context,
                                                               request->error_record);
    if (trust != SXML_STATUS_OK) {
        return trust;
    }
    const sxml_document_loader loader = dynamic_context->document_loader;
    if (loader.operations == NULL || loader.operations->load_document == NULL) {
        return sxml_error_record_report(request->error_record,
                                        &sxml_document_unavailable_error);
    }
    return loader.operations->load_document(loader.state, request, document_node);
}

sxml_status sxml_dynamic_context_parse_document(
    sxml_dynamic_context *dynamic_context,
    const sxml_document_parse_request *request, sxml_item *document_node) {
    const sxml_document_loader loader = dynamic_context->document_loader;
    if (loader.operations == NULL || loader.operations->parse_document == NULL) {
        return sxml_error_record_report(request->error_record,
                                        &sxml_document_unparsable_error);
    }
    return loader.operations->parse_document(loader.state, request, document_node);
}

/* ------------------------------------------------------------ Machine */

static sxml_evaluator_task *sxml_machine_top(sxml_dynamic_context *context) {
    return &context->task_stack.tasks[context->task_stack.task_count - 1];
}

/* Pushes task. Pointers to tasks are invalid afterwards. */
static sxml_status sxml_machine_push(sxml_dynamic_context *context,
                                     const sxml_evaluator_task *task) {
    sxml_evaluator_task_stack *stack = &context->task_stack;
    if (stack->task_count == stack->task_capacity) {
        void *elements = stack->tasks;
        sxml_status status = sxml_evaluator_grow(
            context->allocator,
            &(sxml_evaluator_growth){.elements = &elements,
                                     .element_capacity = &stack->task_capacity,
                                     .element_count = stack->task_count,
                                     .required_count = stack->task_count + 1,
                                     .element_byte_count = sizeof(sxml_evaluator_task),
                                     .alignment = alignof(sxml_evaluator_task)});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        stack->tasks = elements;
    }
    stack->tasks[stack->task_count] = *task;
    stack->task_count += 1;
    return SXML_STATUS_OK;
}

static sxml_status sxml_machine_push_operand(sxml_dynamic_context *context,
                                             const sxml_evaluator_task *operand);

typedef struct sxml_path_cursor_state {
    sxml_forward_path path;
    sxml_register_path_producer producer;
} sxml_path_cursor_state;

/* A sequence cursor belongs to its reader. Native producers suspend
   their evaluator task. Register paths suspend only the axis state. */
struct sxml_sequence_cursor {
    sxml_evaluator_task producer;
    sxml_cursor_selection selection;
    sxml_path_cursor_state *path_state;
    bool has_saved_task;
};

typedef struct sxml_path_sequence_cursor {
    sxml_sequence_cursor cursor;
    sxml_path_cursor_state state;
} sxml_path_sequence_cursor;

/* A task evaluating expression in the frame of function at frame_base. */
static sxml_evaluator_task sxml_expression_task(const sxml_ir_function *function,
                                                size_t frame_base,
                                                sxml_ir_expression_index expression) {
    sxml_evaluator_task task;
    memset(&task, 0, sizeof(task));
    task.task_kind = SXML_EVALUATOR_TASK_KIND_EXPRESSION;
    task.function = function;
    task.frame_base = frame_base;
    task.expression = expression;
    return task;
}

/* A runtime demand can tighten the prefix already known by the compiler. */
static uint64_t sxml_expression_item_demand(const sxml_evaluator_task *task) {
    if (task->delivers_content) {
        return 0;
    }
    const uint32_t fixed = sxml_ir_unit_get_expression(task->function->unit,
                                                       task->expression)->item_demand;
    return task->item_demand == 0 || (fixed != 0 && fixed < task->item_demand)
        ? fixed : task->item_demand;
}

/* Releases the arguments of a CALL task. */
static void sxml_release_arguments(sxml_dynamic_context *context,
                                   sxml_call_state *call) {
    const bool is_inline = call->arguments_are_inline;
    sxml_sequence *arguments = is_inline ? call->inline_arguments : call->arguments;
    for (size_t argument_index = 0; argument_index < call->argument_count;
         argument_index += 1) {
        sxml_sequence_release(arguments[argument_index]);
    }
    if (!is_inline && arguments != NULL) {
        sxml_allocator_release(context->allocator, arguments);
    }
    call->arguments = NULL;
    call->argument_count = 0;
}

static unsigned sxml_most_significant_slot_bit(uint64_t word) {
#if defined(__GNUC__) || defined(__clang__)
    return 63U - (unsigned)__builtin_clzll(word);
#else
    unsigned index = 0;
    while ((word >>= 1) != 0) {
        index += 1;
    }
    return index;
#endif
}

/* Ends the frame at frame_base. Restore only slots that were written. */
static void sxml_machine_pop_frame(sxml_dynamic_context *context, size_t frame_base) {
    sxml_evaluator_frame_stack *frames = &context->frame_stack;
    if (frames->slot_count_in_use <= frame_base) {
        return;
    }
    const size_t first_word = frame_base / 64;
    const uint64_t caller_slots = (UINT64_C(1) << (frame_base % 64)) - 1;
    size_t word_index = (frames->slot_count_in_use - 1) / 64;
    for (;;) {
        const uint64_t keep = word_index == first_word ? caller_slots : 0;
        uint64_t used = frames->written_slots[word_index] & ~keep;
        frames->written_slots[word_index] &= keep;
        while (used != 0) {
            const unsigned bit = sxml_most_significant_slot_bit(used);
            sxml_evaluator_slot *slot = &frames->slots[word_index * 64 + bit];
            const sxml_item item = slot->value.content;
            if (sxml_item_has_cell(item) || item.representation == SXML_ITEM_REPRESENTATION_NODE) {
                sxml_item_release(item);
            }
            *slot = (sxml_evaluator_slot){0};
            used ^= UINT64_C(1) << bit;
        }
        if (word_index == first_word) {
            break;
        }
        word_index -= 1;
    }
    frames->slot_count_in_use = frame_base;
}

static void sxml_release_native_call(sxml_dynamic_context *context,
                                     sxml_native_call_record *record) {
    if (record == NULL) {
        return;
    }
    const sxml_resumable_native_body *body = record->row->resumable_body;
    if (body->release_state != NULL && record->state != NULL) {
        body->release_state(record->state);
    }
    for (size_t argument_index = 0; argument_index < record->argument_count;
         argument_index += 1) {
        sxml_sequence_release(record->arguments[argument_index]);
    }
    sxml_allocator_release(context->allocator, record);
}

static void sxml_release_sequence_cursor(sxml_dynamic_context *context,
                                         sxml_sequence_cursor *cursor) {
    while (cursor != NULL) {
        sxml_sequence_cursor *input = NULL;
        if (cursor->has_saved_task && cursor->producer.task_kind == SXML_EVALUATOR_TASK_KIND_NATIVE_STEP) {
            sxml_evaluator_task *producer = &cursor->producer;
            sxml_item_release(producer->details.call.function_item);
            sxml_release_native_call(context, producer->details.call.native_call);
            sxml_sequence_release(producer->prepared_predicate);
            input = producer->input_cursor;
        }
        sxml_allocator_release(context->allocator, cursor);
        cursor = input;
    }
}

static void sxml_release_sort_state(sxml_dynamic_context *context,
                                    sxml_sort_state *sort_state) {
    if (sort_state == NULL) {
        return;
    }
    for (size_t value_index = 0; value_index < sort_state->next_value_index;
         value_index += 1) {
        sxml_sequence_release(sort_state->key_values[value_index]);
    }
    sxml_allocator_release(context->allocator, sort_state);
}

/* Releases what task holds (not the task's place on the stack). */
static void sxml_machine_release_task(sxml_dynamic_context *context,
                                      sxml_evaluator_task *task) {
    if (task->prepared_predicate.content.representation != SXML_ITEM_REPRESENTATION_NONE) {
        sxml_sequence_release(task->prepared_predicate);
    }
    if (task->input_cursor != NULL) {
        sxml_release_sequence_cursor(context, task->input_cursor);
    }
    if (task->counts_depth) {
        context->evaluation_depth -= 1;
        task->counts_depth = false;
    }
    switch (task->task_kind) {
    case SXML_EVALUATOR_TASK_KIND_EXPRESSION: {
        sxml_loop_state *loop = &task->details.loop;
        if (loop->input.content.representation != SXML_ITEM_REPRESENTATION_NONE) {
            sxml_sequence_release(loop->input);
            loop->input = sxml_sequence_empty();
        }
        if (loop->builder != NULL) {
            sxml_sequence_builder_destroy(loop->builder);
            loop->builder = NULL;
        }
        if (loop->sort_state != NULL) {
            sxml_release_sort_state(context, loop->sort_state);
            loop->sort_state = NULL;
        }
        return;
    }
    case SXML_EVALUATOR_TASK_KIND_CALL:
        sxml_item_release(task->details.call.function_item);
        task->details.call.function_item = (sxml_item){.representation = 0};
        sxml_release_arguments(context, &task->details.call);
        return;
    case SXML_EVALUATOR_TASK_KIND_RETURN:
        sxml_machine_pop_frame(context, task->frame_base);
        return;
    case SXML_EVALUATOR_TASK_KIND_NATIVE_STEP:
        sxml_item_release(task->details.call.function_item);
        task->details.call.function_item = (sxml_item){.representation = 0};
        sxml_release_native_call(context, task->details.call.native_call);
        task->details.call.native_call = NULL;
        return;
    case SXML_EVALUATOR_TASK_KIND_COERCE_RESULT:
        return;
    case SXML_EVALUATOR_TASK_KIND_PART: {
        sxml_evaluator_part_task_state *part = &task->details.part;
        if (part->release_state != NULL && part->state != NULL) {
            part->release_state(context, part->state);
        }
        part->state = NULL;
        return;
    }
    }
}

/* The receiving task nearest below the task at task_index, or NULL
   (src/evaluator_machine_internal.h, "Delivering", D166). */
static sxml_evaluator_part_task_state *sxml_machine_find_receiver(sxml_dynamic_context *context,
                                                                  size_t task_index) {
    size_t index = task_index;
    while (index > 0) {
        index -= 1;
        sxml_evaluator_task *task = &context->task_stack.tasks[index];
        if (task->task_kind == SXML_EVALUATOR_TASK_KIND_PART &&
            task->details.part.receive != NULL) {
            return &task->details.part;
        }
    }
    return NULL;
}

/* Gives value (owned) to the receiver of the task at task_index. */
static sxml_status sxml_machine_deliver(sxml_dynamic_context *context, size_t task_index,
                                        sxml_sequence value) {
    sxml_evaluator_part_task_state *receiver = sxml_machine_find_receiver(context, task_index);
    if (receiver == NULL) {
        sxml_sequence_release(value);
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (sxml_sequence_get_representation(value) == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        return SXML_STATUS_OK;
    }
    return receiver->receive(context, receiver->state, value);
}

/* Pops the top task and hands value (owned) to the task below, or, for a
   delivering task, to its receiver (the task below then gets ()). */
static sxml_status sxml_machine_finish(sxml_dynamic_context *context,
                                       sxml_sequence value) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const bool delivers_content = task->delivers_content;
    sxml_machine_release_task(context, task);
    context->task_stack.task_count -= 1;
    sxml_status status = SXML_STATUS_OK;
    if (delivers_content) {
        status = sxml_machine_deliver(context, context->task_stack.task_count, value);
        value = sxml_sequence_empty();
    }
    sxml_sequence_release(context->task_value);
    context->task_value = value;
    context->has_task_value = true;
    return status;
}

/* Takes the value the task above finished with, owned. */
static sxml_sequence sxml_machine_take_value(sxml_dynamic_context *context) {
    const sxml_sequence value = context->task_value;
    context->task_value = sxml_sequence_empty();
    context->has_task_value = false;
    return value;
}

/* Pops every task down to base_count, releasing what they hold. */
static void sxml_machine_unwind(sxml_dynamic_context *context, size_t base_count) {
    while (context->task_stack.task_count > base_count) {
        sxml_machine_release_task(context, sxml_machine_top(context));
        context->task_stack.task_count -= 1;
    }
    sxml_sequence_release(sxml_machine_take_value(context));
}

/* ------------------------------------------------------------ Frames */

/* Starts a frame of slot_count absent slots at the top of the frame stack
   and writes its base to *frame_base. */
static sxml_status sxml_machine_push_frame(sxml_dynamic_context *context,
                                           uint32_t slot_count,
                                           size_t *frame_base) {
    sxml_evaluator_frame_stack *frames = &context->frame_stack;
    const size_t base = frames->slot_count_in_use;
    const size_t required = base + slot_count;
    if (context->maximum_frame_slot_count != 0 &&
        required > context->maximum_frame_slot_count) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    const size_t required_words = required == 0 ? 0 : (required - 1) / 64 + 1;
    if (required_words > frames->written_word_capacity) {
        const size_t old_words = frames->written_word_capacity;
        void *words = frames->written_slots;
        const sxml_status status = sxml_evaluator_grow(context->allocator,
            &(sxml_evaluator_growth){.elements = &words,
                .element_capacity = &frames->written_word_capacity, .element_count = old_words,
                .required_count = required_words, .element_byte_count = sizeof(uint64_t),
                .alignment = alignof(uint64_t)});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        frames->written_slots = words;
        memset(frames->written_slots + old_words, 0,
               (frames->written_word_capacity - old_words) * sizeof(*frames->written_slots));
    }
    const size_t old_capacity = frames->slot_capacity;
    void *elements = frames->slots;
    sxml_status status = sxml_evaluator_grow(
        context->allocator,
        &(sxml_evaluator_growth){.elements = &elements,
                                 .element_capacity = &frames->slot_capacity,
                                 .element_count = frames->slot_count_in_use,
                                 .required_count = required,
                                 .element_byte_count = sizeof(sxml_evaluator_slot),
                                 .alignment = alignof(sxml_evaluator_slot)});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    frames->slots = elements;
    if (frames->slot_capacity != old_capacity) {
        /* All-zero storage is an absent slot with an empty value. */
        _Static_assert(SXML_EVALUATOR_SLOT_STATE_ABSENT == 0 && SXML_ITEM_REPRESENTATION_NONE == 0,
                       "Zero-initialized slots are absent");
        memset(frames->slots + base, 0, (frames->slot_capacity - base) * sizeof(*frames->slots));
    }
    frames->slot_count_in_use = required;
    *frame_base = base;
    return SXML_STATUS_OK;
}

/* Binds slot (from 1) of the frame at frame_base to value (owned),
   releasing what it held; slot 0 (unused) releases value. */
typedef struct sxml_slot_binding {
    size_t frame_base;
    sxml_ir_slot slot;
} sxml_slot_binding;

static sxml_evaluator_slot *sxml_machine_write_slot(sxml_dynamic_context *context, size_t index) {
    sxml_evaluator_frame_stack *frames = &context->frame_stack;
    frames->written_slots[index / 64] |= UINT64_C(1) << (index % 64);
    return &frames->slots[index];
}

static void sxml_machine_bind(sxml_dynamic_context *context,
                              sxml_slot_binding binding, sxml_sequence value) {
    if (binding.slot.value == 0) {
        sxml_sequence_release(value);
        return;
    }
    sxml_evaluator_slot *slot = sxml_machine_write_slot(context, binding.frame_base + binding.slot.value - 1);
    sxml_sequence_release(slot->value);
    slot->value = value;
    slot->slot_state = SXML_EVALUATOR_SLOT_STATE_BOUND;
}

/* The slot a SLOT or GLOBAL_VARIABLE atom reads in the frame of the top
   task; *slot is NULL for the other atoms. */
static sxml_status sxml_machine_find_slot(sxml_dynamic_context *context, sxml_ir_atom atom,
                                          const sxml_evaluator_slot **found) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_evaluator_slot *slot = NULL;
    switch (atom.atom_kind) {
    case SXML_IR_ATOM_KIND_NONE:
    case SXML_IR_ATOM_KIND_CONSTANT:
        break;
    case SXML_IR_ATOM_KIND_SLOT:
        if (atom.slot.value == 0 || atom.slot.value > task->function->slot_count) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        slot = &context->frame_stack.slots[task->frame_base + atom.slot.value - 1];
        break;
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE: {
        /* The global table of the function's unit (D154); a unit without
           one (a function item called after its evaluation ended) reads
           none: closures capture globals (D55). */
        const sxml_evaluator_global_table *table =
            sxml_evaluator_find_global_table(context, task->function->unit);
        if (table == NULL || atom.global_variable.value == 0 ||
            atom.global_variable.value > table->slot_count) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        slot = &table->slots[atom.global_variable.value - 1];
        break;
    }
    }
    *found = slot;
    return SXML_STATUS_OK;
}

/* Reads atom in the frame of task: borrowed (from the frame, the unit or
   the global table), valid until that place changes. */
static sxml_status sxml_machine_read_atom(sxml_dynamic_context *context,
    sxml_ir_atom atom, sxml_sequence *value) {
    const sxml_evaluator_slot *slot = NULL;
    const sxml_status status = sxml_machine_find_slot(context, atom, &slot);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (slot == NULL) {
        *value = atom.atom_kind == SXML_IR_ATOM_KIND_CONSTANT
                     ? sxml_ir_unit_get_constant(sxml_machine_top(context)->function->unit,
                                                 atom.constant)
                     : sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    switch (slot->slot_state) {
    case SXML_EVALUATOR_SLOT_STATE_ABSENT:
        return sxml_error_record_report(context->error_record,
                                        &sxml_absent_variable_error);
    case SXML_EVALUATOR_SLOT_STATE_BEING_COMPUTED:
        return sxml_error_record_report(context->error_record,
                                        &sxml_circular_variable_error);
    case SXML_EVALUATOR_SLOT_STATE_DEFERRED:
        /* Only the consumer selected by the demand pass may read it. */
        return SXML_STATUS_INVALID_ARGUMENT;
    case SXML_EVALUATOR_SLOT_STATE_BOUND:
        break;
    }
    *value = slot->value;
    return SXML_STATUS_OK;
}

/* Reads atom and retains it. */
static sxml_status sxml_machine_copy_atom(sxml_dynamic_context *context,
    sxml_ir_atom atom, sxml_sequence *value) {
    sxml_status status = sxml_machine_read_atom(context, atom, value);
    if (status == SXML_STATUS_OK) {
        sxml_sequence_retain(*value);
    }
    return status;
}

/* Reads a list of atoms into an array of owned sequences in allocator
   memory (NULL for none). */
static sxml_status sxml_machine_copy_atoms(sxml_dynamic_context *context,
    sxml_ir_atom_list list,
                                           sxml_sequence **values) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_ir_atom_view atoms = sxml_ir_unit_get_atoms(task->function->unit, list);
    *values = NULL;
    if (atoms.atom_count == 0) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        context->allocator,
        (sxml_allocation_request){.byte_count = atoms.atom_count * sizeof(sxml_sequence),
                                  .alignment = alignof(sxml_sequence)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_sequence *array = memory;
    size_t copied_count = 0;
    while (status == SXML_STATUS_OK && copied_count < atoms.atom_count) {
        status = sxml_machine_copy_atom(context, atoms.atoms[copied_count],
                                        &array[copied_count]);
        if (status == SXML_STATUS_OK) {
            copied_count += 1;
        }
    }
    if (status != SXML_STATUS_OK) {
        for (size_t value_index = 0; value_index < copied_count; value_index += 1) {
            sxml_sequence_release(array[value_index]);
        }
        sxml_allocator_release(context->allocator, memory);
        return status;
    }
    *values = array;
    return SXML_STATUS_OK;
}

/* -------------------------------------------------------------- Calls */

/* The arguments and closure of an IR function call. */
typedef struct sxml_ir_call {
    const sxml_ir_function *callee;
    /* Owned, moved into the parameter slots; the array is released. */
    sxml_sequence *arguments;
    size_t argument_count;
    bool arguments_are_inline;
    /* Owns the function item for the duration of a dynamic call. */
    sxml_item function_item;
    /* Borrowed from the function item; retained into the slots. */
    sxml_sequence_view captured_values;
} sxml_ir_call;

static void sxml_release_ir_call(sxml_dynamic_context *context, const sxml_ir_call *call) {
    for (size_t index = 0; index < call->argument_count; ++index) {
        sxml_sequence_release(call->arguments[index]);
    }
    if (!call->arguments_are_inline && call->arguments != NULL) {
        sxml_allocator_release(context->allocator, call->arguments);
    }
    sxml_item_release(call->function_item);
}

static void sxml_take_ir_call_owner(sxml_evaluator_task *task, sxml_ir_call *call) {
    call->function_item = task->details.call.function_item;
    task->details.call.function_item = (sxml_item){.representation = SXML_ITEM_REPRESENTATION_NONE};
    task->details.call.arguments = NULL;
    task->details.call.argument_count = 0;
}

/* Fills the frame at frame_base: parameters, then captured values (D38). */
static void sxml_machine_fill_frame(sxml_dynamic_context *context,
                                    size_t frame_base, sxml_ir_call *call) {
    uint32_t slot_number = 1;
    for (size_t argument_index = 0; argument_index < call->argument_count;
         argument_index += 1) {
        sxml_machine_bind(context,
                          (sxml_slot_binding){.frame_base = frame_base,
                                              .slot = {.value = slot_number}},
                          call->arguments[argument_index]);
        slot_number += 1;
    }
    for (size_t value_index = 0;
         value_index < call->captured_values.sequence_count; value_index += 1) {
        const sxml_sequence value = call->captured_values.sequences[value_index];
        sxml_sequence_retain(value);
        sxml_machine_bind(context,
                          (sxml_slot_binding){.frame_base = frame_base,
                                              .slot = {.value = slot_number}},
                          value);
        slot_number += 1;
    }
    if (!call->arguments_are_inline && call->arguments != NULL) {
        sxml_allocator_release(context->allocator, call->arguments);
    }
    call->arguments = NULL;
    call->argument_count = 0;
}

static sxml_status sxml_add_unbound_global_table(sxml_dynamic_context *context,
                                                 sxml_ir_unit *unit, size_t *table_index);

/*
 * Replaces the task on top with the call of an IR function: a tail
 * call when the task below is the RETURN of the caller's own frame (the
 * call's value is that function's value), which then reuses that frame;
 * otherwise the CALL becomes the RETURN of a new frame. The callee's body
 * is pushed. Takes ownership of the arguments and any function item.
 */
static sxml_status sxml_machine_enter_ir_function(sxml_dynamic_context *context,
                                                  sxml_ir_call *call) {
    const sxml_ir_function *callee = call->callee;
    sxml_evaluator_task *task = sxml_machine_top(context);
    const size_t parameter_count = callee->parameter_count;
    if (call->argument_count != parameter_count ||
        callee->slot_count < parameter_count + call->captured_values.sequence_count) {
        sxml_release_ir_call(context, call);
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (callee->scalar_plan != NULL && task->item_demand == 0 && !task->delivers_content &&
        task->input_cursor == NULL && task->output_cursor == NULL) {
        sxml_sequence result;
        if (sxml_evaluate_scalar_function(context,
                &(sxml_scalar_call){.function = callee, .arguments = call->arguments,
                    .captures = call->captured_values}, &result)) {
            sxml_release_ir_call(context, call);
            return sxml_machine_finish(context, result);
        }
    }
    if (callee->unit->global_variable_count > 1 &&
        sxml_evaluator_find_global_table(context, callee->unit) == NULL) {
        /* A function item of a unit this run has no table for (one made
           by an evaluation that has ended, D154): its unit's globals are
           computed again in this run, on first read (D234); external
           variables and the context value are absent (XPDY0002). D287. */
        size_t table_index = 0;
        const sxml_status table_status =
            sxml_add_unbound_global_table(context, callee->unit, &table_index);
        if (table_status != SXML_STATUS_OK) {
            sxml_release_ir_call(context, call);
            return table_status;
        }
        task = sxml_machine_top(context);
    }
    const size_t task_count = context->task_stack.task_count;
    const uint64_t item_demand = task->item_demand;
    sxml_evaluator_task *below =
        task_count >= 2 ? &context->task_stack.tasks[task_count - 2] : NULL;
    const bool is_tail_call = below != NULL && task->function != NULL &&
                              below->task_kind == SXML_EVALUATOR_TASK_KIND_RETURN &&
                              below->function == task->function &&
                              below->frame_base == task->frame_base;
    sxml_status status = SXML_STATUS_OK;
    size_t frame_base = 0;
    if (is_tail_call) {
        context->task_stack.task_count -= 1;
        sxml_evaluator_task *caller_return = sxml_machine_top(context);
        sxml_machine_pop_frame(context, caller_return->frame_base);
        status = sxml_machine_push_frame(context, callee->slot_count, &frame_base);
        if (status == SXML_STATUS_OK) {
            caller_return->function = callee;
        }
    } else if (context->evaluation_depth >= context->maximum_evaluation_depth) {
        status = SXML_STATUS_LIMIT_EXCEEDED;
    } else {
        status = sxml_machine_push_frame(context, callee->slot_count, &frame_base);
        if (status == SXML_STATUS_OK) {
            task->task_kind = SXML_EVALUATOR_TASK_KIND_RETURN;
            task->function = callee;
            task->frame_base = frame_base;
            task->counts_depth = true;
            context->evaluation_depth += 1;
        }
    }
    if (status == SXML_STATUS_OK) {
        sxml_machine_fill_frame(context, frame_base, call);
        sxml_evaluator_task body = sxml_expression_task(callee, frame_base, callee->body);
        body.item_demand = item_demand;
        /* The body of a delivering call delivers (D166): its value would
           reach the receiver unchanged. */
        body.delivers_content = sxml_machine_top(context)->delivers_content;
        status = sxml_machine_push(context, &body);
    }
    sxml_release_ir_call(context, call);
    return status;
}

/* Turns the CALL task on top into a NATIVE_STEP of a resumable row. */
static sxml_status sxml_machine_start_native_steps(sxml_dynamic_context *context,
                                                   const sxml_native_function *row) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    if (context->evaluation_depth >= context->maximum_evaluation_depth) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    const sxml_resumable_native_body *body = row->resumable_body;
    if ((task->input_cursor != NULL && !body->pulls_input) ||
        (task->output_cursor != NULL && !body->produces_items)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const size_t argument_count = task->details.call.argument_count;
    size_t state_alignment = body->state_alignment == 0 ? 1 : body->state_alignment;
    if (!sxml_alignment_is_valid(state_alignment)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (state_alignment < alignof(sxml_native_call_record)) {
        state_alignment = alignof(sxml_native_call_record);
    }
    size_t arguments_end = 0;
    size_t state_offset = 0;
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(argument_count, sizeof(sxml_sequence),
                                            &arguments_end);
    if (status == SXML_STATUS_OK) {
        status = sxml_size_add(arguments_end, sizeof(sxml_native_call_record),
                               &arguments_end);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_size_align_up(arguments_end, state_alignment, &state_offset);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_size_add(state_offset, body->state_byte_count, &byte_count);
    }
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = state_alignment},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memset(memory, 0, byte_count);
    sxml_native_call_record *record = memory;
    void *arguments_place = (uint8_t *)memory + sizeof(sxml_native_call_record);
    record->arguments = arguments_place;
    for (size_t argument_index = 0; argument_index < argument_count;
         argument_index += 1) {
        record->arguments[argument_index] =
            task->details.call.arguments[argument_index];
    }
    if (task->details.call.arguments != NULL) {
        sxml_allocator_release(context->allocator, task->details.call.arguments);
    }
    task->details.call.arguments = NULL;
    task->details.call.argument_count = 0;
    record->argument_count = argument_count;
    record->row = row;
    record->state = body->state_byte_count == 0 ? NULL : (uint8_t *)memory + state_offset;
    record->step_number = 0;
    /* The call carries its own demand, never the demand of a caller that
       only supplied its source location (D259). */
    record->item_demand = task->delivers_content ? 0 : task->item_demand;
    record->call = (sxml_function_call){
        .function_item = task->details.call.function_item,
        .arguments = {.sequences = record->arguments, .sequence_count = argument_count},
        .dynamic_context = context,
        .item_heap = context->item_heap,
        .error_record = context->error_record};
    task->task_kind = SXML_EVALUATOR_TASK_KIND_NATIVE_STEP;
    task->phase = 0;
    task->details.call.native_call = record;
    task->details.call.native_function = row;
    task->counts_depth = true;
    context->evaluation_depth += 1;
    return SXML_STATUS_OK;
}

/* Runs the leaf function body of the CALL on top and finishes with its
   value. */
static sxml_status sxml_machine_call_leaf(sxml_dynamic_context *context,
                                          const sxml_native_function *row) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_function_call call = {
        .function_item = task->details.call.function_item,
        .arguments = {.sequences = task->details.call.arguments,
                      .sequence_count = task->details.call.argument_count},
        .dynamic_context = context,
        .item_heap = context->item_heap,
        .error_record = context->error_record};
    sxml_sequence result = sxml_sequence_empty();
    sxml_status status = row != NULL ? row->call(&call, &result)
                                     : sxml_function_item_call(&call, &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_machine_finish(context, result);
}

/* The sequence type a map or array called as a function coerces its
   argument to (XDM 4.0, sections 8.2 and 8.4). */
static sxml_sequence_type sxml_collection_parameter_type(sxml_item function_item) {
    return (sxml_sequence_type){
        .item_type = sxml_builtin_type_identifier(
            sxml_item_get_kind(function_item) == SXML_ITEM_KIND_ARRAY
                ? SXML_TYPE_XS_INTEGER
                : SXML_TYPE_XS_ANY_ATOMIC_TYPE),
        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
}

/* Coerces the arguments of the CALL on top to the signature of its
   function item (XPath 4.0, section 4.5.3: the coercion rules apply to
   each argument). */
static sxml_status sxml_machine_coerce_arguments(sxml_dynamic_context *context, sxml_call_signature *signature) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_call_state *call = &task->details.call;
    sxml_status status = sxml_evaluator_describe_call_signature(
        context, call->function_item, signature);
    for (size_t argument_index = 0;
         status == SXML_STATUS_OK && argument_index < call->argument_count;
         argument_index += 1) {
        const sxml_sequence_type type =
            signature->has_function_type
                ? signature->parameter_types.sequence_types[argument_index]
                : sxml_collection_parameter_type(call->function_item);
        if (type.item_type.index == SXML_TYPE_ITEM && type.occurrence == SXML_OCCURRENCE_ZERO_OR_MORE) {
            continue;
        }
        sxml_sequence coerced = sxml_sequence_empty();
        status = sxml_evaluator_coerce(
            context,
            &(sxml_coercion_request){.value = call->arguments[argument_index],
                                     .sequence_type = type,
                                     .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT,
                                     .error_record = context->error_record},
            &coerced);
        if (status == SXML_STATUS_OK) {
            sxml_sequence_release(call->arguments[argument_index]);
            call->arguments[argument_index] = coerced;
        }
    }
    return status;
}

/*
 * Calls the function item a run-time closure wraps (glossary
 * `run_time_closure`, D287) from the CALL task on top, whose arguments are
 * coerced: the task becomes a call of the wrapped item at the closure's
 * place (its IR function and expression), so the callee reads the static
 * context of that place's module (sxml_find_lexical_context); the focus
 * the closure kept follows the arguments, as a static call passes the
 * caller's focus. A native row is called now; any other item is called by
 * the task's next turn.
 */
static sxml_status sxml_machine_call_at_place(sxml_dynamic_context *context,
                                              const sxml_function_item_description *closure) {
    const sxml_sequence_view captured = closure->captured_values;
    if ((captured.sequence_count != 2 && captured.sequence_count != 5) ||
        sxml_sequence_get_representation(captured.sequences[1]) !=
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_function *place = closure->body.state;
    const sxml_item inner = captured.sequences[0].content;
    const int64_t expression_number = captured.sequences[1].content.payload.integer;
    sxml_function_item_description inner_description;
    sxml_status status = sxml_function_item_describe(inner, &inner_description);
    if (status != SXML_STATUS_OK || expression_number <= 0 ||
        expression_number >= (int64_t)place->unit->expression_count) {
        return status != SXML_STATUS_OK ? status : SXML_STATUS_INVALID_ARGUMENT;
    }
    const bool is_native = inner_description.body.operations == &sxml_native_function_body_operations;
    sxml_evaluator_task *task = sxml_machine_top(context);
    if (captured.sequence_count == 5) {
        /* The kept focus after the arguments (glossary `caller_focus`). */
        if (!is_native) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        const size_t argument_count = task->details.call.argument_count;
        void *memory = NULL;
        status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = (argument_count + 3U) * sizeof(sxml_sequence),
                                      .alignment = alignof(sxml_sequence)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_sequence *arguments = memory;
        for (size_t argument_index = 0; argument_index < argument_count; argument_index += 1) {
            arguments[argument_index] = task->details.call.arguments[argument_index];
        }
        for (size_t part_index = 0; part_index < 3; part_index += 1) {
            arguments[argument_count + part_index] = captured.sequences[2 + part_index];
            sxml_sequence_retain(captured.sequences[2 + part_index]);
        }
        if (task->details.call.arguments != NULL) {
            sxml_allocator_release(context->allocator, task->details.call.arguments);
        }
        task->details.call.arguments = arguments;
        task->details.call.argument_count = argument_count + 3U;
    }
    sxml_item_retain(inner);
    const sxml_item closure_item = task->details.call.function_item;
    task->details.call.function_item = inner;
    task->function = place;
    task->expression = (sxml_ir_expression_index){.value = (uint32_t)expression_number};
    /* Released last: it keeps the place and the wrapped item alive. */
    sxml_item_release(closure_item);
    if (!is_native) {
        return SXML_STATUS_OK;
    }
    const sxml_native_function *row = inner_description.body.state;
    if (row->call != NULL) {
        return sxml_machine_call_leaf(context, row);
    }
    if (row->resumable_body == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return sxml_machine_start_native_steps(context, row);
}

/* Runs the CALL task on top: checks and coerces, then dispatches on the
   body (see "Reentry" in the header). */
static sxml_status sxml_machine_step_call(sxml_dynamic_context *context) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    if (task->details.call.callee != NULL) {
        sxml_sequence inline_arguments[SXML_INLINE_IR_ARGUMENT_COUNT];
        const bool is_inline = task->details.call.arguments_are_inline;
        if (is_inline) {
            /* The task becomes a return or disappears on tail calls. Keep
               the arguments independent of it while entering the frame. */
            memcpy(inline_arguments, task->details.call.inline_arguments,
                   task->details.call.argument_count * sizeof(*inline_arguments));
        }
        sxml_ir_call call = {.callee = task->details.call.callee,
                             .arguments = is_inline ? inline_arguments : task->details.call.arguments,
                             .argument_count = task->details.call.argument_count,
                             .arguments_are_inline = is_inline,
                             .captured_values = {.sequences = NULL, .sequence_count = 0}};
        sxml_take_ir_call_owner(task, &call);
        return sxml_machine_enter_ir_function(context, &call);
    }
    if (task->details.call.native_function != NULL) {
        /* A static call of a resumable native row. */
        return sxml_machine_start_native_steps(context,
                                               task->details.call.native_function);
    }
    const sxml_item function_item = task->details.call.function_item;
    sxml_function_item_description description;
    sxml_status status = sxml_function_item_describe(function_item, &description);
    if (status != SXML_STATUS_OK) {
        return sxml_error_record_report(context->error_record,
                                        &sxml_single_function_error);
    }
    if (description.arity != task->details.call.argument_count) {
        return sxml_error_record_report(context->error_record,
                                        &sxml_wrong_arity_error);
    }
    const sxml_function_body_operations *operations = description.body.operations;
    const sxml_ir_function *callee = operations == &sxml_evaluator_function_body_operations
        ? description.body.state : NULL;
    const bool arguments_are_ready = callee != NULL && callee->accepts_unconstrained_arguments &&
        callee->unit->item_heap == context->item_heap &&
        sxml_item_get_type_annotation(function_item).index == callee->signature.index;
    sxml_call_signature signature = {0};
    if (!arguments_are_ready) {
        status = sxml_machine_coerce_arguments(context, &signature);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        task = sxml_machine_top(context);
    }
    if (callee != NULL) {
        sxml_ir_call call = {.callee = callee,
                             .arguments = task->details.call.arguments,
                             .argument_count = task->details.call.argument_count,
                             .captured_values = description.captured_values};
        sxml_take_ir_call_owner(task, &call);
        return sxml_machine_enter_ir_function(context, &call);
    }
    if (operations == &sxml_native_function_body_operations) {
        const sxml_native_function *row = description.body.state;
        if (row->call != NULL) {
            return sxml_machine_call_leaf(context, row);
        }
        if (row->resumable_body == NULL) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        return sxml_machine_start_native_steps(context, row);
    }
    if (operations == &sxml_evaluator_run_time_closure_body_operations) {
        return sxml_machine_call_at_place(context, &description);
    }
    if (operations == &sxml_evaluator_coerced_function_body_operations) {
        /* XPath 4.0, section 3.4.4: call the wrapped function with the
           arguments, then coerce its result to the required result type. */
        if (description.captured_values.sequence_count != 1) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        const sxml_item inner = description.captured_values.sequences[0].content;
        sxml_function_item_description inner_description;
        status = sxml_function_item_describe(inner, &inner_description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        /* A wrapped function of lower arity gets the leading arguments
           (XPath 4.0, section 3.4.4). */
        while (task->details.call.argument_count > inner_description.arity) {
            task->details.call.argument_count -= 1;
            sxml_sequence_release(
                task->details.call.arguments[task->details.call.argument_count]);
        }
        sxml_evaluator_task inner_call = *task;
        inner_call.counts_depth = false;
        /* Its value is coerced first: the COERCE_RESULT task delivers. */
        inner_call.delivers_content = false;
        sxml_item_retain(inner);
        inner_call.details.call.function_item = inner;
        task->task_kind = SXML_EVALUATOR_TASK_KIND_COERCE_RESULT;
        task->details.coercion.sequence_type = signature.result_type;
        task->details.coercion.role = SXML_IR_COERCION_ROLE_FUNCTION_RESULT;
        status = sxml_machine_push(context, &inner_call);
        sxml_item_release(function_item);
        if (status != SXML_STATUS_OK) {
            sxml_evaluator_task released = inner_call;
            sxml_machine_release_task(context, &released);
        }
        return status;
    }
    /* Maps, arrays, constructor functions and host bodies are leaves. */
    return sxml_machine_call_leaf(context, NULL);
}

static sxml_status sxml_add_global_table(sxml_dynamic_context *context,
                                         const sxml_evaluation_request *request,
                                         size_t *table_index);
static sxml_status sxml_start_main_function(sxml_dynamic_context *context,
                                            const sxml_evaluation_request *request,
                                            size_t table_index);

/* A unit evaluation (glossary `unit_evaluation`, D154) asked for by the
   NATIVE_STEP task on top: the unit's global table, then its main function
   and initializers above the task, which runs its next step with the
   value, as after a call. */
static sxml_status sxml_machine_evaluate_unit(sxml_dynamic_context *context,
                                              const sxml_evaluation_request *request) {
    if (request == NULL || request->unit == NULL || !request->unit->is_sealed ||
        sxml_evaluator_find_global_table(context, request->unit) != NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (context->evaluation_depth >= context->maximum_evaluation_depth) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    /* Read before the table is added: the asking code's extension. */
    const struct sxml_unit_evaluation_extension *extension =
        request->extension != NULL ? request->extension
                                   : sxml_dynamic_context_get_unit_extension(context);
    sxml_machine_top(context)->phase = 1;
    size_t table_index = 0;
    sxml_status status = sxml_add_global_table(context, request, &table_index);
    if (status == SXML_STATUS_OK) {
        context->global_tables[table_index].extension = extension;
        status = sxml_start_main_function(context, request, table_index);
    }
    return status;
}

enum {
    SXML_NATIVE_PHASE_CALL_RESULT = 1,
    SXML_NATIVE_PHASE_INPUT_ITEM = 2,
};

/* The consumer's next turn takes the value yielded by its producer. The
   first read pushes an expression task, later reads resume its native
   body. Reading again after the producer finishes gives (). */
static sxml_status sxml_machine_read_cursor_item(sxml_dynamic_context *context,
                                                 sxml_evaluator_task *task) {
    sxml_sequence_cursor *cursor = task->input_cursor;
    if (cursor == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    task->phase = SXML_NATIVE_PHASE_INPUT_ITEM;
    if (cursor->path_state != NULL) {
        sxml_path_cursor_state *path = cursor->path_state;
        sxml_node_reference node;
        uint64_t examined = 0;
        const bool found = sxml_register_path_resume(&path->producer, &path->path, &node, &examined);
        const sxml_status status = sxml_dynamic_context_charge_steps(context, examined);
        if (status == SXML_STATUS_OK && found) {
            sxml_sequence_release(context->task_value);
            context->task_value = sxml_sequence_from_item(sxml_node_item_make(node));
            context->has_task_value = true;
        }
        return status;
    }
    if (!cursor->has_saved_task) {
        return SXML_STATUS_OK;
    }
    sxml_evaluator_task producer = cursor->producer;
    producer.counts_depth = producer.task_kind == SXML_EVALUATOR_TASK_KIND_NATIVE_STEP;
    if (producer.counts_depth && context->evaluation_depth >= context->maximum_evaluation_depth) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    const sxml_status status = sxml_machine_push(context, &producer);
    if (status == SXML_STATUS_OK) {
        cursor->has_saved_task = false;
        context->evaluation_depth += producer.counts_depth ? 1U : 0U;
    }
    return status;
}

static sxml_status sxml_machine_yield_cursor_item(sxml_dynamic_context *context,
                                                  sxml_evaluator_task *task, sxml_sequence value) {
    sxml_sequence_cursor *cursor = task->output_cursor;
    const size_t count = context->task_stack.task_count;
    if (cursor == NULL || count < 2 || !task->counts_depth ||
        context->task_stack.tasks[count - 2].input_cursor != cursor ||
        sxml_sequence_get_representation(value) != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        sxml_sequence_release(value);
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    task->phase = 0;
    task->counts_depth = false;
    context->evaluation_depth -= 1;
    cursor->producer = *task;
    cursor->has_saved_task = true;
    context->task_stack.task_count -= 1;
    sxml_sequence_release(context->task_value);
    context->task_value = value;
    context->has_task_value = true;
    return SXML_STATUS_OK;
}

/* Runs one step of the NATIVE_STEP task on top. */
static sxml_status sxml_machine_step_native(sxml_dynamic_context *context) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_native_call_record *record = task->details.call.native_call;
    sxml_sequence call_result = sxml_sequence_empty();
    if (task->phase == SXML_NATIVE_PHASE_CALL_RESULT &&
        sxml_evaluator_machine_take_caught_status(context) != SXML_STATUS_OK) {
        sxml_evaluator_machine_forget_caught_error(context);
        sxml_item_heap_clear_raised_error(context->item_heap);
    } else if (task->phase == SXML_NATIVE_PHASE_CALL_RESULT ||
               task->phase == SXML_NATIVE_PHASE_INPUT_ITEM) {
        call_result = sxml_machine_take_value(context);
    }
    task->catches_errors = false;
    sxml_native_step step = {.step_kind = SXML_NATIVE_STEP_KIND_FINISH,
                             .result = sxml_sequence_empty(),
                             .function_item = {.representation = 0},
                             .arguments = {.sequences = NULL, .sequence_count = 0}};
    const sxml_status status = record->row->resumable_body->step(
        &(sxml_native_step_request){.call = &record->call,
                                    .state = record->state,
                                    .step_number = record->step_number,
                                    .call_result = call_result,
                                    .item_demand = record->item_demand,
                                    .has_input_cursor = task->input_cursor != NULL,
                                    .yields_items = task->output_cursor != NULL,
                                    .selection = task->input_cursor == NULL ? NULL : &task->input_cursor->selection},
        &step);
    record->step_number += 1;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (step.step_kind) {
    case SXML_NATIVE_STEP_KIND_FINISH:
        if (task->output_cursor != NULL &&
            sxml_sequence_get_representation(step.result) != SXML_SEQUENCE_REPRESENTATION_EMPTY) {
            sxml_sequence_release(step.result);
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        return sxml_machine_finish(context, step.result);
    case SXML_NATIVE_STEP_KIND_CALL:
        break;
    case SXML_NATIVE_STEP_KIND_EVALUATE_UNIT:
        return sxml_machine_evaluate_unit(context, step.unit_evaluation);
    case SXML_NATIVE_STEP_KIND_READ_ITEM:
        return sxml_machine_read_cursor_item(context, task);
    case SXML_NATIVE_STEP_KIND_YIELD_ITEM:
        return sxml_machine_yield_cursor_item(context, task, step.result);
    }
    /* The step asks for a call: copy what it lends, then run the call as
       any dynamic call. */
    sxml_evaluator_task call = sxml_expression_task(task->function, task->frame_base,
                                                    task->expression);
    call.task_kind = SXML_EVALUATOR_TASK_KIND_CALL;
    call.details.call = (sxml_call_state){.function_item = step.function_item,
                                          .callee = NULL,
                                          .native_function = NULL,
                                          .arguments = NULL,
                                          .argument_count = 0,
                                          .native_call = NULL};
    const size_t argument_count = step.arguments.sequence_count;
    if (argument_count > 0) {
        void *memory = NULL;
        sxml_status allocation_status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = argument_count * sizeof(sxml_sequence),
                                      .alignment = alignof(sxml_sequence)},
            &memory);
        if (allocation_status != SXML_STATUS_OK) {
            return allocation_status;
        }
        call.details.call.arguments = memory;
        for (size_t argument_index = 0; argument_index < argument_count;
             argument_index += 1) {
            call.details.call.arguments[argument_index] =
                step.arguments.sequences[argument_index];
            sxml_sequence_retain(step.arguments.sequences[argument_index]);
        }
        call.details.call.argument_count = argument_count;
    }
    sxml_item_retain(step.function_item);
    task->phase = SXML_NATIVE_PHASE_CALL_RESULT;
    task->catches_errors = step.ignores_call_errors;
    sxml_status push_status = sxml_machine_push(context, &call);
    if (push_status != SXML_STATUS_OK) {
        sxml_machine_release_task(context, &call);
    }
    return push_status;
}

/* Finishes the COERCE_RESULT task on top with the coerced value. */
static sxml_status sxml_machine_step_coerce_result(sxml_dynamic_context *context) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_sequence value = sxml_machine_take_value(context);
    sxml_sequence coerced = sxml_sequence_empty();
    const sxml_status status = sxml_evaluator_coerce(
        context,
        &(sxml_coercion_request){.value = value,
                                 .sequence_type = task->details.coercion.sequence_type,
                                 .role = task->details.coercion.role,
                                 .error_record = context->error_record},
        &coerced);
    sxml_sequence_release(value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_machine_finish(context, coerced);
}

/* ------------------------------------------------------- Leaf helpers */

static sxml_status sxml_machine_atomize(sxml_dynamic_context *context,
                                        sxml_sequence value, sxml_sequence *atomized) {
    return sxml_evaluator_atomize(
        context,
        &(sxml_atomization_request){.value = value,
                                    .error_record = context->error_record},
        atomized);
}

/* True when an item of an atomized value is a date, time or duration, so
   the operator needs the implicit timezone. */
typedef struct sxml_temporal_check {
    bool has_temporal_item;
} sxml_temporal_check;

/* True for an integer range in either order (D143). */
static bool sxml_is_integer_range(sxml_sequence value) {
    const sxml_sequence_representation representation =
        sxml_sequence_get_representation(value);
    return representation == SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE ||
           representation == SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE;
}

static sxml_status sxml_value_has_temporal_item(sxml_sequence value,
                                                sxml_temporal_check *check) {
    check->has_temporal_item = false;
    /* A compact integer sequence may be far too long to walk:
       "1 = 1 to 100000000000" (found by tests/fuzz/xpath_evaluate_fuzz.c). */
    sxml_integer_formula formula;
    if (sxml_is_integer_range(value) || sxml_sequence_read_integer_formula(value, &formula)) {
        return SXML_STATUS_OK;
    }
    sxml_atomic_vector column;
    if (sxml_sequence_read_atomic_vector(value, &column) && column.all_inline_integers) {
        return SXML_STATUS_OK;
    }
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(value);
    for (;;) {
        sxml_iteration_step step;
        sxml_status status = sxml_sequence_iterator_next(&iterator, NULL, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            return status;
        }
        const uint32_t primitive = sxml_atomic_item_get_primitive_type(step.item).index;
        if (primitive >= SXML_TYPE_XS_DURATION && primitive <= SXML_TYPE_XS_G_MONTH) {
            check->has_temporal_item = true;
            return SXML_STATUS_OK;
        }
    }
}

/* The implicit timezone when an operand needs it, else 0 without reading
   the clock. */
static sxml_status sxml_machine_operand_timezone(sxml_dynamic_context *context,
                                                 const sxml_sequence *operands,
                                                 int16_t *offset_minutes) {
    *offset_minutes = 0;
    for (size_t operand_index = 0; operand_index < 2; operand_index += 1) {
        sxml_temporal_check check = {.has_temporal_item = false};
        sxml_status status =
            sxml_value_has_temporal_item(operands[operand_index], &check);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (check.has_temporal_item) {
            return sxml_dynamic_context_read_implicit_timezone(context, offset_minutes);
        }
    }
    return SXML_STATUS_OK;
}

static sxml_comparison_operator sxml_comparison_operator_of(
    sxml_ir_binary_operator binary_operator) {
    switch (binary_operator) {
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
        return SXML_COMPARISON_OPERATOR_NOT_EQUAL;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
        return SXML_COMPARISON_OPERATOR_LESS;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
        return SXML_COMPARISON_OPERATOR_LESS_OR_EQUAL;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
        return SXML_COMPARISON_OPERATOR_GREATER;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
        return SXML_COMPARISON_OPERATOR_GREATER_OR_EQUAL;
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
    case SXML_IR_BINARY_OPERATOR_ADD:
    case SXML_IR_BINARY_OPERATOR_SUBTRACT:
    case SXML_IR_BINARY_OPERATOR_MULTIPLY:
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_MODULO:
    case SXML_IR_BINARY_OPERATOR_IS:
    case SXML_IR_BINARY_OPERATOR_IS_NOT:
    case SXML_IR_BINARY_OPERATOR_PRECEDES:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS:
    case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
    case SXML_IR_BINARY_OPERATOR_RANGE:
    case SXML_IR_BINARY_OPERATOR_UNION:
    case SXML_IR_BINARY_OPERATOR_INTERSECT:
    case SXML_IR_BINARY_OPERATOR_EXCEPT:
    case SXML_IR_BINARY_OPERATOR_CONCATENATE:
        break;
    }
    return SXML_COMPARISON_OPERATOR_EQUAL;
}

static sxml_arithmetic_operator sxml_arithmetic_operator_of(
    sxml_ir_binary_operator binary_operator) {
    switch (binary_operator) {
    case SXML_IR_BINARY_OPERATOR_SUBTRACT:
        return SXML_ARITHMETIC_OPERATOR_SUBTRACT;
    case SXML_IR_BINARY_OPERATOR_MULTIPLY:
        return SXML_ARITHMETIC_OPERATOR_MULTIPLY;
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
        return SXML_ARITHMETIC_OPERATOR_DIVIDE;
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
        return SXML_ARITHMETIC_OPERATOR_INTEGER_DIVIDE;
    case SXML_IR_BINARY_OPERATOR_MODULO:
        return SXML_ARITHMETIC_OPERATOR_MODULO;
    case SXML_IR_BINARY_OPERATOR_ADD:
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_IS:
    case SXML_IR_BINARY_OPERATOR_IS_NOT:
    case SXML_IR_BINARY_OPERATOR_PRECEDES:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS:
    case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
    case SXML_IR_BINARY_OPERATOR_RANGE:
    case SXML_IR_BINARY_OPERATOR_UNION:
    case SXML_IR_BINARY_OPERATOR_INTERSECT:
    case SXML_IR_BINARY_OPERATOR_EXCEPT:
    case SXML_IR_BINARY_OPERATOR_CONCATENATE:
        break;
    }
    return SXML_ARITHMETIC_OPERATOR_ADD;
}

static sxml_node_comparison_operator sxml_node_comparison_operator_of(
    sxml_ir_binary_operator binary_operator) {
    switch (binary_operator) {
    case SXML_IR_BINARY_OPERATOR_IS_NOT:
        return SXML_NODE_COMPARISON_OPERATOR_IS_NOT;
    case SXML_IR_BINARY_OPERATOR_PRECEDES:
        return SXML_NODE_COMPARISON_OPERATOR_PRECEDES;
    case SXML_IR_BINARY_OPERATOR_FOLLOWS:
        return SXML_NODE_COMPARISON_OPERATOR_FOLLOWS;
    case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
        return SXML_NODE_COMPARISON_OPERATOR_PRECEDES_OR_IS;
    case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
        return SXML_NODE_COMPARISON_OPERATOR_FOLLOWS_OR_IS;
    case SXML_IR_BINARY_OPERATOR_IS:
    case SXML_IR_BINARY_OPERATOR_ADD:
    case SXML_IR_BINARY_OPERATOR_SUBTRACT:
    case SXML_IR_BINARY_OPERATOR_MULTIPLY:
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_MODULO:
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_RANGE:
    case SXML_IR_BINARY_OPERATOR_UNION:
    case SXML_IR_BINARY_OPERATOR_INTERSECT:
    case SXML_IR_BINARY_OPERATOR_EXCEPT:
    case SXML_IR_BINARY_OPERATOR_CONCATENATE:
        break;
    }
    return SXML_NODE_COMPARISON_OPERATOR_IS;
}

/* One operand of "to": empty, or one xs:integer (an xs:untypedAtomic is
   cast to it); written, owned, to *integer_value. */
static sxml_status sxml_range_operand(sxml_dynamic_context *context,
                                      sxml_sequence operand,
                                      sxml_sequence *integer_value) {
    sxml_single_operand single;
    sxml_status status = sxml_operator_read_single_operand(
        operand, context->error_record, &single);
    if (status == SXML_STATUS_INVALID_ARGUMENT) {
        return sxml_error_record_report(context->error_record,
                                        &sxml_range_operand_error);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!single.has_item) {
        *integer_value = sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(context->item_heap);
    const sxml_type_identifier annotation = sxml_item_get_type_annotation(single.item);
    if (sxml_atomic_item_get_primitive_type(single.item).index ==
        SXML_TYPE_XS_UNTYPED_ATOMIC) {
        return sxml_cast_make_value(
            context->item_heap,
            &(sxml_cast_request){
                .value = sxml_sequence_from_item(single.item),
                .target_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                .allows_empty = false,
                .namespace_bindings = {.namespace_bindings = NULL,
                                       .namespace_binding_count = 0},
                .error_record = context->error_record},
            integer_value);
    }
    if (!sxml_type_registry_is_derived_from(
            registry,
            (sxml_type_pair){.derived_type = annotation,
                             .base_type = sxml_builtin_type_identifier(
                                 SXML_TYPE_XS_INTEGER)})) {
        return sxml_error_record_report(context->error_record,
                                        &sxml_range_operand_error);
    }
    sxml_item_retain(single.item);
    *integer_value = sxml_sequence_from_item(single.item);
    return SXML_STATUS_OK;
}

/* "to" (XPath 4.0, section 4.8.2) over atomized operands. */
static sxml_status sxml_make_range_value(sxml_dynamic_context *context,
                                         const sxml_sequence *operands,
                                         sxml_sequence *result) {
    sxml_sequence first = sxml_sequence_empty();
    sxml_sequence last = sxml_sequence_empty();
    sxml_status status = sxml_range_operand(context, operands[0], &first);
    if (status == SXML_STATUS_OK) {
        status = sxml_range_operand(context, operands[1], &last);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_representation first_representation =
            sxml_sequence_get_representation(first);
        const sxml_sequence_representation last_representation =
            sxml_sequence_get_representation(last);
        if (first_representation == SXML_SEQUENCE_REPRESENTATION_EMPTY ||
            last_representation == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
            *result = sxml_sequence_empty();
        } else if (sxml_item_get_representation(first.content) ==
                       SXML_ITEM_REPRESENTATION_INTEGER &&
                   sxml_item_get_representation(last.content) ==
                       SXML_ITEM_REPRESENTATION_INTEGER) {
            status = sxml_sequence_make_integer_range(
                context->item_heap,
                (sxml_integer_range){.first_integer = first.content.payload.integer,
                                     .last_integer = last.content.payload.integer},
                result);
        } else {
            /* A bound beyond int64_t (D36): empty when the range is empty,
               otherwise more items than sxml counts (FOAR0002, which QT4
               rangeExpr-31 allows). */
            sxml_sequence greater = sxml_sequence_empty();
            status = sxml_operator_make_value_comparison(
                context->item_heap,
                &(sxml_comparison_request){
                    .comparison_operator = SXML_COMPARISON_OPERATOR_GREATER,
                    .left_operand = first,
                    .right_operand = last,
                    .implicit_timezone_offset_minutes = 0,
                    .namespace_bindings = {.namespace_bindings = NULL,
                                           .namespace_binding_count = 0},
                    .error_record = context->error_record},
                &greater);
            if (status == SXML_STATUS_OK) {
                const bool is_empty = greater.content.payload.integer != 0;
                sxml_sequence_release(greater);
                if (is_empty) {
                    *result = sxml_sequence_empty();
                } else {
                    status = sxml_error_record_report(context->error_record,
                                                      &sxml_range_overflow_error);
                }
            }
        }
    }
    sxml_sequence_release(first);
    sxml_sequence_release(last);
    return status;
}

/* Text being concatenated in allocator memory. */
typedef struct sxml_text_buffer {
    sxml_allocator allocator;
    uint8_t *bytes;
    size_t byte_count;
    size_t byte_capacity;
} sxml_text_buffer;

static sxml_status sxml_text_buffer_append(sxml_text_buffer *buffer,
                                           sxml_byte_view text) {
    if (text.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    size_t required = 0;
    sxml_status status = sxml_size_add(buffer->byte_count, text.byte_count, &required);
    if (status == SXML_STATUS_OK) {
        void *elements = buffer->bytes;
        status = sxml_evaluator_grow(
            buffer->allocator,
            &(sxml_evaluator_growth){.elements = &elements,
                                     .element_capacity = &buffer->byte_capacity,
                                     .element_count = buffer->byte_count,
                                     .required_count = required,
                                     .element_byte_count = 1,
                                     .alignment = 1});
        buffer->bytes = elements;
    }
    if (status == SXML_STATUS_OK) {
        memcpy(buffer->bytes + buffer->byte_count, text.bytes, text.byte_count);
        buffer->byte_count = required;
    }
    return status;
}

/* Appends the canonical text of an atomic item (casting to xs:string, F&O
   4.0, section 19.1.2). */
static sxml_status sxml_text_buffer_append_item(sxml_dynamic_context *context,
                                                sxml_text_buffer *buffer,
                                                sxml_item item) {
    uint8_t output[SXML_CAST_CANONICAL_TEXT_CAPACITY];
    sxml_canonical_text text;
    sxml_status status = sxml_cast_write_canonical_text(
        context->item_heap,
        &(sxml_canonical_text_request){
            .item = item, .output = {.bytes = output, .byte_count = sizeof(output)}},
        &text);
    if (status != SXML_STATUS_CAPACITY_EXCEEDED) {
        return status == SXML_STATUS_OK ? sxml_text_buffer_append(buffer, text.text)
                                        : status;
    }
    void *memory = NULL;
    status = sxml_allocator_allocate(
        context->allocator,
        (sxml_allocation_request){.byte_count = text.required_byte_count, .alignment = 1},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = sxml_cast_write_canonical_text(
        context->item_heap,
        &(sxml_canonical_text_request){
            .item = item,
            .output = {.bytes = memory, .byte_count = text.required_byte_count}},
        &text);
    if (status == SXML_STATUS_OK) {
        status = sxml_text_buffer_append(buffer, text.text);
    }
    sxml_allocator_release(context->allocator, memory);
    return status;
}

/* "||" (XPath 4.0, section 4.10.1) over atomized operands: "$a || $b is
   equivalent to fn:concat($a, $b)", which joins every item of each
   operand (F&O 4.0, 5.4.1, xs:anyAtomicType* arguments). */
static sxml_status sxml_make_concatenation_value(sxml_dynamic_context *context,
                                                 const sxml_sequence *operands,
                                                 sxml_sequence *result) {
    sxml_text_buffer buffer = {.allocator = context->allocator,
                               .bytes = NULL,
                               .byte_count = 0,
                               .byte_capacity = 0};
    sxml_status status = SXML_STATUS_OK;
    for (size_t operand_index = 0; status == SXML_STATUS_OK && operand_index < 2;
         operand_index += 1) {
        sxml_sequence_iterator iterator = sxml_sequence_iterator_start(operands[operand_index]);
        while (status == SXML_STATUS_OK) {
            sxml_iteration_step step;
            status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
            if (status != SXML_STATUS_OK || !step.has_item) {
                break;
            }
            status = sxml_text_buffer_append_item(context, &buffer, step.item);
        }
    }
    sxml_item item = {.representation = 0};
    if (status == SXML_STATUS_OK) {
        status = sxml_atomic_item_make(
            context->item_heap,
            &(sxml_atomic_item_request){
                .type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                          .datum_details = {.string = {.utf8 = {.bytes = buffer.bytes,
                                                                .byte_count =
                                                                    buffer.byte_count},
                                                       .codepoint_count = 0,
                                                       .is_ascii = false}}}},
            &item);
    }
    if (buffer.bytes != NULL) {
        sxml_allocator_release(context->allocator, buffer.bytes);
    }
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(item);
    }
    return status;
}

/* A BINARY expression over its operands (borrowed). */
typedef struct sxml_binary_operands {
    sxml_ir_binary_operator binary_operator;
    /* Borrowed, as evaluated. */
    sxml_sequence raw_operands[2];
    /* What a general comparison casts xs:untypedAtomic to xs:QName with. */
    sxml_namespace_binding_view namespace_bindings;
    /* The static context whose default collation strings compare under:
       the expression's module's, or NULL for the running one's. */
    const sxml_ir_static_context *static_context;
} sxml_binary_operands;

/* Charges one step per pair of items of two atomized operands (D89). A
   count that fails is left for the comparison to raise. */
static sxml_status sxml_charge_item_pairs(sxml_dynamic_context *context,
                                          const sxml_sequence *operands) {
    uint64_t left_count = 0;
    uint64_t right_count = 0;
    if (sxml_sequence_count(operands[0], NULL, &left_count) != SXML_STATUS_OK ||
        sxml_sequence_count(operands[1], NULL, &right_count) != SXML_STATUS_OK) {
        return SXML_STATUS_OK;
    }
    const uint64_t pair_count = right_count != 0 && left_count > UINT64_MAX / right_count
                                    ? UINT64_MAX
                                    : left_count * right_count;
    return sxml_dynamic_context_charge_steps(context, pair_count);
}

/* Whether binary_operator is a value or general comparison. */
static bool sxml_binary_operator_compares(sxml_ir_binary_operator binary_operator) {
    switch (binary_operator) {
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
        return true;
    case SXML_IR_BINARY_OPERATOR_ADD:
    case SXML_IR_BINARY_OPERATOR_SUBTRACT:
    case SXML_IR_BINARY_OPERATOR_MULTIPLY:
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_MODULO:
    case SXML_IR_BINARY_OPERATOR_IS:
    case SXML_IR_BINARY_OPERATOR_IS_NOT:
    case SXML_IR_BINARY_OPERATOR_PRECEDES:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS:
    case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
    case SXML_IR_BINARY_OPERATOR_RANGE:
    case SXML_IR_BINARY_OPERATOR_UNION:
    case SXML_IR_BINARY_OPERATOR_INTERSECT:
    case SXML_IR_BINARY_OPERATOR_EXCEPT:
    case SXML_IR_BINARY_OPERATOR_CONCATENATE:
        break;
    }
    return false;
}

/* The static context of module module_number of unit (glossary
   ir_module), or NULL for 0, a number out of range or a module without
   one: then the running module's applies (D163). */
static const sxml_ir_static_context *sxml_module_static_context(const sxml_ir_unit *unit,
                                                                uint32_t module_number) {
    if (unit == NULL || module_number == 0 || module_number >= unit->module_count ||
        !unit->modules[module_number].has_static_context) {
        return NULL;
    }
    return &unit->modules[module_number].static_context;
}

static bool sxml_read_comparable_text(sxml_item item, sxml_string *text) {
    if (item.representation == SXML_ITEM_REPRESENTATION_NODE) {
        sxml_node_reference node;
        sxml_byte_view bytes;
        return sxml_item_get_node(item, &node) == SXML_STATUS_OK &&
               node.tree != NULL && node.tree->is_completed_arena && node.namespace_number == 0 &&
               sxml_arena_flat_untyped_text(node, &bytes) &&
               sxml_string_from_utf8(bytes, text) == SXML_STATUS_OK;
    }
    if (item.representation != SXML_ITEM_REPRESENTATION_ATOMIC_CELL ||
        (item.flags != SXML_TYPE_XS_STRING && item.flags != SXML_TYPE_XS_UNTYPED_ATOMIC)) {
        return false;
    }
    sxml_atomic_datum datum;
    if (sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_STRING) {
        return false;
    }
    *text = datum.datum_details.string;
    return true;
}

/* Fast singleton comparisons need neither an atomized copy nor a clock. */
static bool sxml_try_singleton_comparison(sxml_dynamic_context *context,
                                          const sxml_binary_operands *binary,
                                          sxml_sequence *result, sxml_status *status) {
    const sxml_item left = binary->raw_operands[0].content;
    const sxml_item right = binary->raw_operands[1].content;
    sxml_ordering ordering;
    if (left.representation == right.representation &&
        (left.representation == SXML_ITEM_REPRESENTATION_INTEGER ||
         left.representation == SXML_ITEM_REPRESENTATION_BOOLEAN)) {
        const int64_t l = left.payload.integer;
        const int64_t r = right.payload.integer;
        ordering = (sxml_ordering)((l > r) - (l < r));
    } else {
        sxml_string left_text, right_text;
        if (!sxml_read_comparable_text(left, &left_text) ||
            !sxml_read_comparable_text(right, &right_text)) {
            return false;
        }
        ordering = sxml_string_compare(left_text, right_text);
    }
    const sxml_ir_static_context *static_context = binary->static_context != NULL
        ? binary->static_context : sxml_dynamic_context_get_static_context(context);
    if (static_context != NULL && static_context->default_collation_uri.byte_count != 0) {
        return false;
    }
    const sxml_ir_binary_operator operator = binary->binary_operator;
    *status = operator >= SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL
        ? sxml_dynamic_context_charge_steps(context, 1) : SXML_STATUS_OK;
    if (*status == SXML_STATUS_OK) {
        const bool matches = sxml_ordering_satisfies(sxml_comparison_operator_of(operator), ordering);
        *result = sxml_sequence_from_item(matches ? sxml_atomic_item_true() : sxml_atomic_item_false());
    }
    return true;
}

static sxml_status sxml_make_binary_value(sxml_dynamic_context *context,
                                          const sxml_binary_operands *binary,
                                          sxml_sequence *result) {
    const sxml_ir_binary_operator binary_operator = binary->binary_operator;
    const sxml_sequence *raw_operands = binary->raw_operands;
    switch (binary_operator) {
    case SXML_IR_BINARY_OPERATOR_IS:
    case SXML_IR_BINARY_OPERATOR_IS_NOT:
    case SXML_IR_BINARY_OPERATOR_PRECEDES:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS:
    case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
        /* GNode comparisons take the operands as they are (4.11.3). */
        return sxml_operator_make_node_comparison(
            &(sxml_node_comparison_request){
                .node_comparison_operator =
                    sxml_node_comparison_operator_of(binary_operator),
                .left_operand = raw_operands[0],
                .right_operand = raw_operands[1],
                .error_record = context->error_record},
            result);
    case SXML_IR_BINARY_OPERATOR_UNION:
    case SXML_IR_BINARY_OPERATOR_INTERSECT:
    case SXML_IR_BINARY_OPERATOR_EXCEPT:
        return sxml_evaluator_make_node_set_value(
            context,
            &(sxml_node_set_request){
                .node_set_operator =
                    binary_operator == SXML_IR_BINARY_OPERATOR_UNION
                        ? SXML_NODE_SET_OPERATOR_UNION
                        : (binary_operator == SXML_IR_BINARY_OPERATOR_INTERSECT
                               ? SXML_NODE_SET_OPERATOR_INTERSECT
                               : SXML_NODE_SET_OPERATOR_EXCEPT),
                .left_operand = raw_operands[0],
                .right_operand = raw_operands[1],
                .error_record = context->error_record},
            result);
    case SXML_IR_BINARY_OPERATOR_ADD:
    case SXML_IR_BINARY_OPERATOR_SUBTRACT:
    case SXML_IR_BINARY_OPERATOR_MULTIPLY:
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_MODULO:
        /* Inline integers are already atomized and need neither promotion
           nor the implicit timezone. Overflow and arithmetic errors use
           the generic path. */
        if (sxml_item_get_representation(raw_operands[0].content) == SXML_ITEM_REPRESENTATION_INTEGER &&
            sxml_item_get_representation(raw_operands[1].content) == SXML_ITEM_REPRESENTATION_INTEGER &&
            sxml_operator_inline_integer_arithmetic(
                sxml_arithmetic_operator_of(binary_operator), raw_operands[0].content.payload.integer,
                raw_operands[1].content.payload.integer, result)) {
            return SXML_STATUS_OK;
        }
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL: {
        sxml_status status;
        if (sxml_try_singleton_comparison(context, binary, result, &status)) {
            return status;
        }
        break;
    }
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_RANGE:
    case SXML_IR_BINARY_OPERATOR_CONCATENATE:
        break;
    }
    /* Every other operator atomizes its operands (2.5.3). */
    sxml_sequence operands[2] = {sxml_sequence_empty(), sxml_sequence_empty()};
    sxml_status status = sxml_machine_atomize(context, raw_operands[0], &operands[0]);
    if (status == SXML_STATUS_OK) {
        status = sxml_machine_atomize(context, raw_operands[1], &operands[1]);
    }
    int16_t timezone = 0;
    if (status == SXML_STATUS_OK && binary_operator != SXML_IR_BINARY_OPERATOR_RANGE &&
        binary_operator != SXML_IR_BINARY_OPERATOR_CONCATENATE) {
        status = sxml_machine_operand_timezone(context, operands, &timezone);
    }
    /* Strings compare under the default collation (XPath 4.0, sections
       4.11.1 and 4.11.2; F&O 4.0, 5.2.7; D213). */
    sxml_collation collation = sxml_collation_codepoint();
    const sxml_collation *default_collation = NULL;
    if (status == SXML_STATUS_OK && sxml_binary_operator_compares(binary_operator)) {
        const sxml_function_call call = {.dynamic_context = context,
                                         .item_heap = context->item_heap,
                                         .error_record = context->error_record};
        /* An empty URI asks for the running module's default collation;
           the expression's module names its own, empty for the Unicode
           codepoint collation. */
        const sxml_byte_view default_uri =
            binary->static_context == NULL
                ? (sxml_byte_view){.bytes = NULL, .byte_count = 0}
                : binary->static_context->default_collation_uri;
        if (binary->static_context == NULL || default_uri.byte_count > 0) {
            status = sxml_function_library_find_collation(&call, default_uri, &collation);
        }
        if (status == SXML_STATUS_OK && !sxml_collation_is_codepoint_order(&collation)) {
            default_collation = &collation;
        }
    }
    if (status == SXML_STATUS_OK) {
        switch (binary_operator) {
        case SXML_IR_BINARY_OPERATOR_ADD:
        case SXML_IR_BINARY_OPERATOR_SUBTRACT:
        case SXML_IR_BINARY_OPERATOR_MULTIPLY:
        case SXML_IR_BINARY_OPERATOR_DIVIDE:
        case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
        case SXML_IR_BINARY_OPERATOR_MODULO:
            status = sxml_operator_make_arithmetic_value(
                context->item_heap,
                &(sxml_arithmetic_request){
                    .arithmetic_operator = sxml_arithmetic_operator_of(binary_operator),
                    .left_operand = operands[0],
                    .right_operand = operands[1],
                    .implicit_timezone_offset_minutes = timezone,
                    .error_record = context->error_record},
                result);
            break;
        case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
        case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
        case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
        case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
        case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
        case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
            status = sxml_operator_make_value_comparison(
                context->item_heap,
                &(sxml_comparison_request){
                    .comparison_operator = sxml_comparison_operator_of(binary_operator),
                    .left_operand = operands[0],
                    .right_operand = operands[1],
                    .implicit_timezone_offset_minutes = timezone,
                    .namespace_bindings = {.namespace_bindings = NULL,
                                           .namespace_binding_count = 0},
                    .error_record = context->error_record,
                    .collation = default_collation},
                result);
            break;
        case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
        case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
        case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
        case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
        case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
        case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL: {
            sxml_item item = {.representation = 0};
            bool handled;
            bool matches;
            status = sxml_evaluator_compare_integer_sequences(
                context, sxml_comparison_operator_of(binary_operator), operands, &handled, &matches);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (handled) {
                *result = sxml_sequence_from_item(matches ? sxml_atomic_item_true() : sxml_atomic_item_false());
                break;
            }
            /* A general comparison compares every pair (XPath 4.0, section
               4.11.2): charge them first, so long operands cannot run
               unbounded (D89). Counting is O(1) for ranges. */
            status = sxml_charge_item_pairs(context, operands);
            if (status != SXML_STATUS_OK) {
                break;
            }
            /* An xs:untypedAtomic compared with an xs:QName is cast to
               xs:QName with the statically known namespaces (XPath 4.0,
               4.8.2; F&O 4.0, 23.1.2.5). */
            status = sxml_operator_make_general_comparison(
                context->item_heap,
                &(sxml_comparison_request){
                    .comparison_operator = sxml_comparison_operator_of(binary_operator),
                    .left_operand = operands[0],
                    .right_operand = operands[1],
                    .implicit_timezone_offset_minutes = timezone,
                    .namespace_bindings = binary->namespace_bindings,
                    .error_record = context->error_record,
                    .collation = default_collation},
                &item);
            if (status == SXML_STATUS_OK) {
                *result = sxml_sequence_from_item(item);
            }
            break;
        }
        case SXML_IR_BINARY_OPERATOR_RANGE:
            status = sxml_make_range_value(context, operands, result);
            break;
        case SXML_IR_BINARY_OPERATOR_CONCATENATE:
            status = sxml_make_concatenation_value(context, operands, result);
            break;
        case SXML_IR_BINARY_OPERATOR_IS:
        case SXML_IR_BINARY_OPERATOR_IS_NOT:
        case SXML_IR_BINARY_OPERATOR_PRECEDES:
        case SXML_IR_BINARY_OPERATOR_FOLLOWS:
        case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
        case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
        case SXML_IR_BINARY_OPERATOR_UNION:
        case SXML_IR_BINARY_OPERATOR_INTERSECT:
        case SXML_IR_BINARY_OPERATOR_EXCEPT:
            status = SXML_STATUS_INVALID_ARGUMENT;
            break;
        }
    }
    sxml_sequence_release(operands[0]);
    sxml_sequence_release(operands[1]);
    return status;
}

/* ------------------------------------------------- Lookups, constructors */

/* Appends the member of array at the position key (from 1). */
typedef struct sxml_array_key {
    sxml_item array;
    sxml_item key;
} sxml_array_key;

static sxml_status sxml_lookup_array_member(sxml_dynamic_context *context,
                                           sxml_array_key array_key,
                                           sxml_sequence *member) {
    const sxml_item array = array_key.array;
    sxml_item key = array_key.key;
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(context->item_heap);
    if (sxml_item_is_atomic(key) &&
        !sxml_type_registry_is_derived_from(
            registry,
            (sxml_type_pair){
                .derived_type = sxml_item_get_type_annotation(key),
                .base_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER)})) {
        /* data($K) ! array:get($V, .) (XPath 4.0, 4.15.3.1): a key is
           coerced to xs:integer, so an untyped key is cast and a decimal
           or double of integral value relabelled (3.4.2). An integer is
           never heap-allocated, so the coerced key needs no release. */
        sxml_sequence coerced = sxml_sequence_empty();
        sxml_status status = sxml_evaluator_coerce(
            context,
            &(sxml_coercion_request){
                .value = sxml_sequence_from_item(key),
                .sequence_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .role = SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT,
                .error_record = context->error_record},
            &coerced);
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_get_item(
                coerced, (sxml_item_request){.item_index = 0, .error_record = NULL}, &key);
        }
        if (status == SXML_STATUS_OK &&
            sxml_item_get_representation(key) != SXML_ITEM_REPRESENTATION_INTEGER) {
            /* An xs:integer beyond int64_t: beyond every array. */
            status = sxml_error_record_report(context->error_record, &sxml_array_bounds_error);
        }
        sxml_sequence_release(coerced);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (!sxml_item_is_atomic(key) ||
        !sxml_type_registry_is_derived_from(
            registry,
            (sxml_type_pair){
                .derived_type = sxml_item_get_type_annotation(key),
                .base_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER)})) {
        return sxml_error_record_report(context->error_record, &sxml_array_key_error);
    }
    size_t member_count = 0;
    sxml_status status = sxml_array_get_size(array, &member_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    /* An integer beyond int64_t is beyond every array. */
    if (sxml_item_get_representation(key) != SXML_ITEM_REPRESENTATION_INTEGER ||
        key.payload.integer < 1 || (uint64_t)key.payload.integer > member_count) {
        return sxml_error_record_report(context->error_record,
                                        &sxml_array_bounds_error);
    }
    return sxml_array_get_member(array, (size_t)(key.payload.integer - 1), member);
}

/* Borrows one selected value after the key has been atomized. */
static sxml_status sxml_lookup_collection_member(sxml_dynamic_context *context, sxml_item_pair pair,
                                                 sxml_sequence *value) {
    if (pair.first.representation == SXML_ITEM_REPRESENTATION_ARRAY_CELL) {
        return sxml_lookup_array_member(context, (sxml_array_key){.array = pair.first, .key = pair.second}, value);
    }
    sxml_map_lookup lookup;
    const sxml_status status = sxml_map_find(pair.first, pair.second, &lookup);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (lookup.is_found) {
        *value = lookup.entry.value;
    } else if (sxml_item_get_type_annotation(pair.first).index != SXML_TYPE_MAP) {
        /* A record has an entry for every field (XPath 4.0, 4.15.3.1). */
        return sxml_error_record_report(context->error_record, &sxml_record_lookup_error);
    } else {
        *value = sxml_sequence_empty();
    }
    return SXML_STATUS_OK;
}

/* The values a lookup selects in one map or array (XPath 4.0, section
   4.7.3); keys NULL for the wildcard. */
typedef struct sxml_lookup_target {
    sxml_item item;
    const sxml_sequence *keys;
} sxml_lookup_target;

static sxml_status sxml_lookup_all_map_values(sxml_dynamic_context *context, sxml_item map,
                                              sxml_sequence_builder *builder) {
    sxml_map_entry_cursor cursor;
    sxml_status status = sxml_map_entry_cursor_start(map, &cursor);
    while (status == SXML_STATUS_OK) {
        sxml_map_entry_step step;
        status = sxml_map_entry_cursor_next(&cursor, &step);
        if (status != SXML_STATUS_OK || !step.has_entry) {
            break;
        }
        status = sxml_sequence_builder_append_sequence(builder, step.entry.value, context->error_record);
    }
    return status;
}

static sxml_status sxml_lookup_in_item(sxml_dynamic_context *context,
                                       sxml_lookup_target target,
                                       sxml_sequence_builder *builder) {
    const sxml_item_kind kind = sxml_item_get_kind(target.item);
    if (kind != SXML_ITEM_KIND_MAP && kind != SXML_ITEM_KIND_ARRAY) {
        return sxml_error_record_report(context->error_record,
                                        &sxml_lookup_operand_error);
    }
    sxml_status status = SXML_STATUS_OK;
    if (target.keys == NULL) {
        /* "?*": every value, in entry or member order. */
        if (kind == SXML_ITEM_KIND_MAP) {
            return sxml_lookup_all_map_values(context, target.item, builder);
        }
        size_t part_count = 0;
        status = sxml_array_get_size(target.item, &part_count);
        for (size_t part_index = 0; status == SXML_STATUS_OK && part_index < part_count;
             part_index += 1) {
            sxml_sequence value = sxml_sequence_empty();
            status = sxml_array_get_member(target.item, part_index, &value);
            if (status == SXML_STATUS_OK) {
                status = sxml_sequence_builder_append_sequence(builder, value,
                                                               context->error_record);
            }
        }
        return status;
    }
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(*target.keys);
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        sxml_sequence value;
        status = sxml_lookup_collection_member(context, (sxml_item_pair){.first = target.item, .second = step.item},
                                                &value);
        if (status == SXML_STATUS_OK && value.content.representation != SXML_ITEM_REPRESENTATION_NONE) {
            status = sxml_sequence_builder_append_sequence(builder, value, context->error_record);
        }
    }
    return status;
}

static sxml_status sxml_lookup_single_atomic_key(sxml_dynamic_context *context, sxml_item_pair pair,
                                                sxml_sequence *result) {
    sxml_sequence value;
    sxml_status status = sxml_lookup_collection_member(context, pair, &value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_sequence_representation source = sxml_sequence_get_representation(sxml_sequence_get_slice_base(value));
    if (source != SXML_SEQUENCE_REPRESENTATION_LAZY && source != SXML_SEQUENCE_REPRESENTATION_CONCATENATION) {
        sxml_sequence_retain(value);
        *result = value;
        return SXML_STATUS_OK;
    }
    /* A deferred member is still read here, before returning the lookup. */
    sxml_sequence_builder *builder = NULL;
    status = sxml_sequence_builder_create(context->allocator,
        &(sxml_sequence_builder_configuration){.item_heap = context->item_heap}, &builder);
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_builder_append_sequence(builder, value, context->error_record);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_builder_finish(builder, result);
    }
    sxml_sequence_builder_destroy(builder);
    return status;
}

/* LOOKUP: for each item of the value, the values its keys select. */
static sxml_status sxml_make_lookup_value(sxml_dynamic_context *context,
    const sxml_ir_lookup *lookup,
                                          sxml_sequence *result) {
    sxml_sequence value = sxml_sequence_empty();
    sxml_sequence keys = sxml_sequence_empty();
    sxml_status status = sxml_machine_read_atom(context, lookup->value, &value);
    const bool is_wildcard = lookup->key.atom_kind == SXML_IR_ATOM_KIND_NONE;
    if (status == SXML_STATUS_OK && is_wildcard && value.content.representation == SXML_ITEM_REPRESENTATION_ARRAY_CELL) {
        return sxml_function_library_array_items(
            &(sxml_function_call){.arguments = {.sequences = &value, .sequence_count = 1},
                .dynamic_context = context, .item_heap = context->item_heap, .error_record = context->error_record},
            result);
    }
    if (status == SXML_STATUS_OK && !is_wildcard) {
        sxml_sequence raw_keys = sxml_sequence_empty();
        status = sxml_machine_read_atom(context, lookup->key, &raw_keys);
        if (status == SXML_STATUS_OK) {
            if ((value.content.representation == SXML_ITEM_REPRESENTATION_MAP_CELL ||
                 value.content.representation == SXML_ITEM_REPRESENTATION_ARRAY_CELL) &&
                sxml_item_is_atomic(raw_keys.content)) {
                return sxml_lookup_single_atomic_key(context,
                    (sxml_item_pair){.first = value.content, .second = raw_keys.content}, result);
            }
            status = sxml_machine_atomize(context, raw_keys, &keys);
        }
    }
    sxml_sequence_builder *builder = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_builder_create(
            context->allocator,
            &(sxml_sequence_builder_configuration){.item_heap = context->item_heap},
            &builder);
    }
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(value);
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        if (sxml_item_get_kind(step.item) != SXML_ITEM_KIND_JSON_NODE) {
            status = sxml_lookup_in_item(
                context,
                (sxml_lookup_target){.item = step.item, .keys = is_wildcard ? NULL : &keys},
                builder);
            continue;
        }
        /* A JNode is coerced to its ·jvalue·, whose items must be maps or
           arrays (XPath 4.0, section 4.15.3; F&O 4.0, fn:jvalue, notes). */
        sxml_json_node_description description;
        status = sxml_json_node_describe(step.item, &description);
        if (status != SXML_STATUS_OK) {
            break;
        }
        sxml_sequence_iterator value_iterator =
            sxml_sequence_iterator_start(description.json_value);
        while (status == SXML_STATUS_OK) {
            sxml_iteration_step value_step;
            status = sxml_sequence_iterator_next(&value_iterator, context->error_record,
                                                 &value_step);
            if (status != SXML_STATUS_OK || !value_step.has_item) {
                break;
            }
            status = sxml_lookup_in_item(
                context,
                (sxml_lookup_target){.item = value_step.item,
                                     .keys = is_wildcard ? NULL : &keys},
                builder);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_builder_finish(builder, result);
    }
    sxml_sequence_builder_destroy(builder);
    sxml_sequence_release(keys);
    return status;
}

/* Map entries collected for a map constructor, keys and values owned. */
typedef struct sxml_entry_list {
    sxml_allocator allocator;
    sxml_map_entry *entries;
    size_t entry_count;
    size_t entry_capacity;
} sxml_entry_list;

static sxml_status sxml_entry_list_add(sxml_entry_list *list, sxml_map_entry entry) {
    void *elements = list->entries;
    sxml_status status = sxml_evaluator_grow(
        list->allocator,
        &(sxml_evaluator_growth){.elements = &elements,
                                 .element_capacity = &list->entry_capacity,
                                 .element_count = list->entry_count,
                                 .required_count = list->entry_count + 1,
                                 .element_byte_count = sizeof(sxml_map_entry),
                                 .alignment = alignof(sxml_map_entry)});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    list->entries = elements;
    sxml_item_retain(entry.key);
    sxml_sequence_retain(entry.value);
    list->entries[list->entry_count] = entry;
    list->entry_count += 1;
    return SXML_STATUS_OK;
}

static void sxml_entry_list_finalize(sxml_entry_list *list) {
    for (size_t entry_index = 0; entry_index < list->entry_count; entry_index += 1) {
        sxml_item_release(list->entries[entry_index].key);
        sxml_sequence_release(list->entries[entry_index].value);
    }
    if (list->entries != NULL) {
        sxml_allocator_release(list->allocator, list->entries);
    }
}

/* Adds the entries of one map. */
static sxml_status sxml_entry_list_add_map_entries(sxml_entry_list *list, sxml_item map) {
    size_t entry_count = 0;
    sxml_status status = sxml_map_get_size(map, &entry_count);
    for (size_t entry_index = 0; status == SXML_STATUS_OK && entry_index < entry_count;
         entry_index += 1) {
        sxml_map_entry entry;
        status = sxml_map_get_entry(map, entry_index, &entry);
        if (status == SXML_STATUS_OK) {
            status = sxml_entry_list_add(list, entry);
        }
    }
    return status;
}

/* Adds the maps a constructor entry without a value delivers (XPath 4.0,
   section 4.15.1.1): each item is a map, or a JNode converted to maps; a
   JNode with a ·jkey· (every JNode but a root) is the single-entry map of
   its ·jkey· and ·jvalue·, any other its ·jvalue·, which must be maps.
   Anything else is XPTY0004. */
static sxml_status sxml_entry_list_add_maps(sxml_dynamic_context *context,
                                            sxml_entry_list *list, sxml_sequence maps) {
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(maps);
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        const sxml_item_kind kind = sxml_item_get_kind(step.item);
        if (kind == SXML_ITEM_KIND_MAP) {
            status = sxml_entry_list_add_map_entries(list, step.item);
            continue;
        }
        if (kind != SXML_ITEM_KIND_JSON_NODE) {
            return sxml_error_record_report(context->error_record,
                                            &sxml_map_merge_error);
        }
        sxml_json_node_description description;
        status = sxml_json_node_describe(step.item, &description);
        if (status != SXML_STATUS_OK) {
            break;
        }
        /* A JNode with a ·jkey· gives its entry: a child, or a root that
           keeps a copied JNode's key (XSLT 4.0, 11.9.1.2). */
        if (description.json_key.representation != SXML_ITEM_REPRESENTATION_NONE) {
            status = sxml_entry_list_add(
                list, (sxml_map_entry){.key = description.json_key,
                                       .value = description.json_value});
            continue;
        }
        sxml_sequence_iterator value_iterator =
            sxml_sequence_iterator_start(description.json_value);
        while (status == SXML_STATUS_OK) {
            sxml_iteration_step value_step;
            status = sxml_sequence_iterator_next(&value_iterator, context->error_record,
                                                 &value_step);
            if (status != SXML_STATUS_OK || !value_step.has_item) {
                break;
            }
            if (sxml_item_get_kind(value_step.item) != SXML_ITEM_KIND_MAP) {
                return sxml_error_record_report(context->error_record,
                                                &sxml_map_merge_error);
            }
            status = sxml_entry_list_add_map_entries(list, value_step.item);
        }
    }
    return status;
}

/* MAP_CONSTRUCTOR: keys atomized, one atomic item each; duplicates raise
   XQDY0137 (XPath 4.0, section 4.7.1). */
static sxml_status sxml_make_map_value(sxml_dynamic_context *context,
    const sxml_ir_map_constructor *constructor,
                                       sxml_sequence *result) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_ir_map_entry_view entries =
        sxml_ir_unit_get_map_entries(task->function->unit, constructor->entries);
    sxml_entry_list list = {.allocator = context->allocator,
                            .entries = NULL,
                            .entry_count = 0,
                            .entry_capacity = 0};
    sxml_status status = SXML_STATUS_OK;
    for (size_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < entries.map_entry_count;
         entry_index += 1) {
        const sxml_ir_map_entry *entry = &entries.map_entries[entry_index];
        sxml_sequence raw_key = sxml_sequence_empty();
        status = sxml_machine_read_atom(context, entry->key, &raw_key);
        if (status != SXML_STATUS_OK) {
            break;
        }
        if (entry->value.atom_kind == SXML_IR_ATOM_KIND_NONE) {
            status = sxml_entry_list_add_maps(context, &list, raw_key);
            continue;
        }
        sxml_sequence key = sxml_sequence_empty();
        sxml_sequence value = sxml_sequence_empty();
        status = sxml_machine_atomize(context, raw_key, &key);
        if (status == SXML_STATUS_OK &&
            sxml_sequence_get_representation(key) !=
                SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
            status = sxml_error_record_report(context->error_record, &sxml_map_key_error);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_machine_read_atom(context, entry->value, &value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_entry_list_add(
                &list, (sxml_map_entry){.key = key.content, .value = value});
        }
        sxml_sequence_release(key);
    }
    sxml_item map = {.representation = 0};
    if (status == SXML_STATUS_OK) {
        status = sxml_map_make(
            context->item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = list.entries,
                                .map_entry_count = list.entry_count},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_REJECT,
                .error_record = context->error_record},
            &map);
    }
    sxml_entry_list_finalize(&list);
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(map);
    }
    return status;
}

static sxml_status sxml_materialize_array_items(sxml_dynamic_context *context, sxml_sequence content,
                                                sxml_item *array) {
    uint64_t item_count = 0;
    sxml_status status = sxml_sequence_count(content, context->error_record, &item_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK && item_count > SIZE_MAX / sizeof(sxml_sequence)) {
        status = SXML_STATUS_ARITHMETIC_OVERFLOW;
    }
    if (status == SXML_STATUS_OK && item_count > 0) {
        status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){
                .byte_count = (size_t)item_count * sizeof(sxml_sequence),
                .alignment = alignof(sxml_sequence)},
            &memory);
    }
    sxml_sequence *item_members = memory;
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(content);
    size_t member_index = 0;
    while (status == SXML_STATUS_OK && member_index < item_count) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status == SXML_STATUS_OK && step.has_item) {
            item_members[member_index] = sxml_sequence_from_item(step.item);
            member_index += 1;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_array_make(
            context->item_heap,
            (sxml_sequence_view){.sequences = item_members,
                                 .sequence_count = member_index},
            array);
    }
    if (memory != NULL) {
        sxml_allocator_release(context->allocator, memory);
    }
    return status;
}

/* ARRAY_CONSTRUCTOR (XPath 4.0, section 4.7.2). */
static sxml_status sxml_make_array_value(sxml_dynamic_context *context,
    const sxml_ir_array_constructor *constructor,
                                         sxml_sequence *result) {
    sxml_sequence *members = NULL;
    sxml_status status =
        sxml_machine_copy_atoms(context, constructor->members, &members);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const size_t atom_count = constructor->members.atom_count;
    sxml_item array = {.representation = 0};
    if (constructor->array_form == SXML_IR_ARRAY_FORM_SQUARE) {
        status = sxml_array_make(
            context->item_heap,
            (sxml_sequence_view){.sequences = members, .sequence_count = atom_count},
            &array);
    } else {
        /* "array { E }": each item of E is one member. */
        const sxml_sequence content = atom_count == 1 ? members[0] : sxml_sequence_empty();
        status = sxml_array_make_stored_items(context->item_heap, content, &array);
        if (status == SXML_STATUS_OK && array.representation == SXML_ITEM_REPRESENTATION_NONE) {
            status = sxml_materialize_array_items(context, content, &array);
        }
    }
    for (size_t member_index = 0; member_index < atom_count; member_index += 1) {
        sxml_sequence_release(members[member_index]);
    }
    if (members != NULL) {
        sxml_allocator_release(context->allocator, members);
    }
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(array);
    }
    return status;
}

/* The answer of a castable expression whose cast raised status: false
   for the cast's own errors (XPath 4.0, section 4.19.3: a failed
   coercion, atomization or cast), status for the others. */
static sxml_status sxml_castable_answer(sxml_status status, sxml_sequence *result) {
    if (status == SXML_STATUS_OK || status == SXML_STATUS_DYNAMIC_ERROR ||
        status == SXML_STATUS_TYPE_ERROR) {
        *result = sxml_sequence_from_item(status == SXML_STATUS_OK ? sxml_atomic_item_true()
                                                                   : sxml_atomic_item_false());
        return SXML_STATUS_OK;
    }
    return status;
}

/* A cast to an array, map or record type (glossary `composite_cast`;
   XPath 4.0, sections 4.19.2.5 to 4.19.2.7): value is coerced under the
   cast rules to the target type, once or optionally. */
typedef struct sxml_composite_cast {
    const sxml_ir_expression *expression;
    sxml_sequence value;
    sxml_namespace_binding_view namespace_bindings;
} sxml_composite_cast;

static sxml_status sxml_make_composite_cast(sxml_dynamic_context *context,
                                            const sxml_composite_cast *composite,
                                            sxml_sequence *result) {
    const sxml_ir_expression *expression = composite->expression;
    const bool is_castable = expression->expression_kind == SXML_IR_EXPRESSION_KIND_CASTABLE;
    sxml_error_record trial_record = {.value = NULL};
    sxml_sequence cast = sxml_sequence_empty();
    sxml_status status = sxml_evaluator_coerce(
        context,
        &(sxml_coercion_request){
            .value = composite->value,
            .sequence_type = {.item_type = expression->cast.target_type,
                              .occurrence = expression->cast.allows_empty
                                                ? SXML_OCCURRENCE_ZERO_OR_ONE
                                                : SXML_OCCURRENCE_EXACTLY_ONE},
            .role = SXML_IR_COERCION_ROLE_VARIABLE,
            .error_record = is_castable ? &trial_record : context->error_record,
            .applies_cast_rules = true,
            .namespace_bindings = composite->namespace_bindings},
        &cast);
    if (!is_castable) {
        if (status == SXML_STATUS_OK) {
            *result = cast;
        }
        return status;
    }
    if (status == SXML_STATUS_OK) {
        sxml_sequence_release(cast);
    }
    return sxml_castable_answer(status, result);
}

/* CAST and CASTABLE (XPath 4.0, section 4.19). */
/* An untyped attribute or flat element supplies its text as xs:untypedAtomic.
   The common inline integer uses the lexical read shared with the register VM. */
typedef struct sxml_untyped_numeric_cast {
    sxml_type_identifier target;
    sxml_sequence value;
} sxml_untyped_numeric_cast;

/* INVALID_ARGUMENT leaves this cast to ordinary atomization. */
static sxml_status sxml_cast_untyped_numeric_node(sxml_dynamic_context *context,
                                                 sxml_untyped_numeric_cast cast,
                                                 sxml_sequence *result) {
    const sxml_type_identifier target = cast.target;
    if (cast.value.content.representation != SXML_ITEM_REPRESENTATION_NODE ||
        (target.index != SXML_TYPE_XS_INTEGER && target.index != SXML_TYPE_XS_DECIMAL &&
         target.index != SXML_TYPE_XS_FLOAT && target.index != SXML_TYPE_XS_DOUBLE)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_node_reference node;
    sxml_byte_view text;
    if (sxml_item_get_node(cast.value.content, &node) != SXML_STATUS_OK) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (node.tree->is_completed_arena && node.namespace_number == 0 &&
        sxml_arena_flat_untyped_text(node, &text)) {
        int64_t integer;
        if (target.index == SXML_TYPE_XS_INTEGER && sxml_lexical_read_inline_integer(text, &integer)) {
            *result = sxml_sequence_from_item(sxml_atomic_item_from_integer(integer));
            return SXML_STATUS_OK;
        }
    } else {
        sxml_node_description description;
        if (sxml_node_describe(node, &description) != SXML_STATUS_OK ||
            description.node_kind != SXML_NODE_KIND_ATTRIBUTE ||
            !sxml_type_annotation_is_untyped(description.type_annotation) ||
            sxml_node_get_content(node, &text) != SXML_STATUS_OK) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    return sxml_cast_make_value_from_text(
        context->item_heap,
        &(sxml_text_cast_request){.text = text, .target_type = target,
                                  .error_record = context->error_record},
        result);
}

static sxml_status sxml_make_cast_value(sxml_dynamic_context *context,
                                        const sxml_ir_expression *expression,
                                        sxml_sequence *result) {
    const sxml_ir_cast *cast = &expression->cast;
    const bool is_castable = expression->expression_kind == SXML_IR_EXPRESSION_KIND_CASTABLE;
    /* A cast to xs:QName resolves prefixes with the statically known
       namespaces (F&O 4.0, section 19.1.9; D84): the cast's own, which
       XQuery records inside direct constructors, or the running module's
       (D263). */
    const sxml_namespace_binding_view namespace_bindings =
        cast->namespace_bindings.namespace_binding_count != 0
            ? sxml_ir_unit_get_namespace_bindings(sxml_machine_top(context)->function->unit,
                                                  cast->namespace_bindings)
            : sxml_dynamic_context_get_static_namespaces(context);
    sxml_sequence value = sxml_sequence_empty();
    sxml_sequence atomized = sxml_sequence_empty();
    sxml_type_description target;
    sxml_status status = sxml_type_registry_describe_type(
        sxml_item_heap_get_type_registry(context->item_heap), cast->target_type, &target);
    if (status == SXML_STATUS_OK) {
        status = sxml_machine_read_atom(context, cast->value, &value);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!is_castable) {
        const sxml_status numeric_status = sxml_cast_untyped_numeric_node(context,
            (sxml_untyped_numeric_cast){.target = cast->target_type, .value = value}, result);
        if (numeric_status != SXML_STATUS_INVALID_ARGUMENT) {
            return numeric_status;
        }
    }
    if (target.variety == SXML_TYPE_VARIETY_ARRAY || target.variety == SXML_TYPE_VARIETY_MAP ||
        target.variety == SXML_TYPE_VARIETY_RECORD) {
        status = sxml_make_composite_cast(
            context,
            &(sxml_composite_cast){.expression = expression,
                                   .value = value,
                                   .namespace_bindings = namespace_bindings},
            result);
        return status;
    }
    if (is_castable) {
        /* An error atomizing the operand makes it not castable (XPath 4.0,
           section 4.19.3). */
        sxml_error_record trial_record = {.value = NULL};
        status = sxml_evaluator_atomize(
            context,
            &(sxml_atomization_request){.value = value, .error_record = &trial_record},
            &atomized);
        if (status == SXML_STATUS_TYPE_ERROR) {
            return sxml_castable_answer(status, result);
        }
        if (status != SXML_STATUS_OK && context->error_record != NULL) {
            *context->error_record = trial_record;
        }
    } else {
        status = sxml_machine_atomize(context, value, &atomized);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_cast_request request = {
        .value = atomized,
        .target_type = cast->target_type,
        .allows_empty = cast->allows_empty,
        .namespace_bindings = namespace_bindings,
        .error_record = context->error_record};
    if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_CAST) {
        status = sxml_cast_make_value(context->item_heap, &request, result);
    } else {
        sxml_castability castability = {.is_castable = false};
        status = sxml_cast_test_castability(context->item_heap, &request, &castability);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(castability.is_castable
                                                  ? sxml_atomic_item_true()
                                                  : sxml_atomic_item_false());
        }
    }
    sxml_sequence_release(atomized);
    return status;
}

/* RAISE: the error lowering proved (XPDY0002 for "." without focus, ...). */
static sxml_status sxml_raise_error(sxml_dynamic_context *context,
                                    const sxml_ir_raise *raise) {
    if (context->error_record != NULL) {
        *context->error_record = (sxml_error_record){
            .code = raise->error_code,
            .value = NULL,
            .diagnostic = {.description = raise->description,
                           .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                                        .line_number = 0,
                                        .column_number = 0,
                                        .byte_offset = 0}}};
    }
    return sxml_status_has_error_record(raise->error_status) ? raise->error_status
                                                             : SXML_STATUS_DYNAMIC_ERROR;
}

/* ---------------------------------------------------------------- Loops */

/* Binds the focus slots of a MAP, FILTER or SORT. */
typedef struct sxml_focus_binding {
    size_t frame_base;
    sxml_ir_focus focus;
    /* Borrowed; retained into the slot. */
    sxml_sequence value;
    uint64_t position;
    uint64_t size;
} sxml_focus_binding;

static void sxml_machine_bind_focus(sxml_dynamic_context *context,
                                    const sxml_focus_binding *binding) {
    sxml_sequence_retain(binding->value);
    sxml_machine_bind(context,
                      (sxml_slot_binding){.frame_base = binding->frame_base,
                                          .slot = binding->focus.context_value},
                      binding->value);
    sxml_machine_bind(context,
                      (sxml_slot_binding){.frame_base = binding->frame_base,
                                          .slot = binding->focus.context_position},
                      sxml_sequence_from_item(
                          sxml_atomic_item_from_integer((int64_t)binding->position)));
    sxml_machine_bind(context,
                      (sxml_slot_binding){.frame_base = binding->frame_base,
                                          .slot = binding->focus.context_size},
                      sxml_sequence_from_item(
                          sxml_atomic_item_from_integer((int64_t)binding->size)));
}

/* Reads a loop's input into the task (owned) and counts it when the size
   is read (fn:last()). */
typedef struct sxml_loop_input {
    sxml_ir_atom input;
    /* True when the context size is read (fn:last()). */
    bool needs_size;
} sxml_loop_input;

static sxml_status sxml_loop_start(sxml_dynamic_context *context,
                                   sxml_loop_input loop_input) {
    const sxml_ir_atom input = loop_input.input;
    const bool needs_size = loop_input.needs_size;
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_loop_state *loop = &task->details.loop;
    sxml_status status = sxml_machine_copy_atom(context, input, &loop->input);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    loop->iterator = sxml_sequence_iterator_start(loop->input);
    loop->position = 0;
    loop->size = 0;
    loop->item_demand = 0;
    loop->item_count = 0;
    if (needs_size) {
        status = sxml_sequence_count(loop->input, context->error_record, &loop->size);
    }
    task->phase = 1;
    return status;
}

/* Appends value (owned) to the loop's builder. */
static sxml_status sxml_loop_append(sxml_dynamic_context *context,
                                    sxml_loop_state *loop, sxml_sequence value) {
    sxml_status status = SXML_STATUS_OK;
    if (loop->item_demand != 0) {
        uint64_t value_count = 0;
        status = sxml_sequence_count(value, context->error_record, &value_count);
        loop->item_count += value_count;
    }
    if (status == SXML_STATUS_OK &&
        sxml_sequence_get_representation(value) != SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        if (loop->builder == NULL) {
            status = sxml_sequence_builder_create(
                context->allocator,
                &(sxml_sequence_builder_configuration){.item_heap = context->item_heap},
                &loop->builder);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_builder_append_sequence(loop->builder, value,
                                                           context->error_record);
        }
    }
    sxml_sequence_release(value);
    return status;
}

/* True when a loop whose value is read for its first items only (an
   item demand, glossary `item_demand`, D259) has made them: the rest of
   the value is never read, so the loop stops. The items it skips are not
   evaluated, nor are their errors raised (XPath 4.0, 2.6.4). */
static bool sxml_loop_has_enough(const sxml_loop_state *loop) {
    return loop->item_demand != 0 && loop->item_count >= loop->item_demand;
}

/* Takes the item demand of the loop's expression, unless the task
   delivers its value into a construction (D166), which reads every item.
   A path's MAP takes it only over one origin: over several, its first
   items are not the first in document order. map is NULL for a FILTER. */
static sxml_status sxml_loop_take_demand(sxml_dynamic_context *context,
                                         const sxml_ir_map *map) {
    const bool is_path = map != NULL && (map->flags & SXML_IR_MAP_REQUIRES_NODES) != 0;
    sxml_evaluator_task *task = sxml_machine_top(context);
    const uint64_t demand = sxml_expression_item_demand(task);
    if (demand == 0) {
        return SXML_STATUS_OK;
    }
    if (is_path) {
        uint64_t origin_count = 0;
        const sxml_status status =
            sxml_sequence_count(task->details.loop.input, context->error_record, &origin_count);
        if (status != SXML_STATUS_OK || origin_count != 1) {
            return status;
        }
    }
    task->details.loop.item_demand = demand;
    return SXML_STATUS_OK;
}

/* Finishes the loop on top with what its builder collected. */
static sxml_status sxml_loop_finish(sxml_dynamic_context *context) {
    sxml_loop_state *loop = &sxml_machine_top(context)->details.loop;
    sxml_sequence value = sxml_sequence_empty();
    if (loop->builder != NULL) {
        sxml_status status = sxml_sequence_builder_finish(loop->builder, &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return sxml_machine_finish(context, value);
}

/* ---------------------------------------------- Selectors over JNodes */

/*
 * XPath 4.0 (editor's draft), section 4.7.3: in E1/E2, when the item N
 * that supplies the focus is a JNode and E2 is not a navigational
 * expression, the selector interpretation applies: E2 is the dynamic node
 * test {E2} on the child axis (section 4.7.5.4), evaluated with an absent
 * focus (XPDY0002 when it depends on the focus), and the result is the
 * children of N whose ·jkey· is atomic-equal to an item of E2's atomized
 * value. Otherwise E2 is evaluated with N as the focus.
 *
 * Whether E2 is navigational is decided from the IR of the path MAP's
 * body (lowering keeps E2's shape): the context value ".", an axis step
 * (STEP), a path (a MAP that requires nodes, DOCUMENT_ORDER), the root of
 * an absolute path (fn:root, TREAT), a filter of a navigational input,
 * and union, intersect, except, sequences, conditionals and lets whose
 * results are all navigational. A body too large for the fixed tables
 * below counts as navigational (the Phase 1 behaviour).
 */

/* Bits of the task phase of a path's MAP beyond bit 0, which
   sxml_loop_start sets. */
enum {
    /* The body now running is a selector for loop->current_item. */
    SXML_MAP_PHASE_SELECTING = 1U << 1U,
    /* The body was analysed; NAVIGATIONAL holds the outcome. */
    SXML_MAP_PHASE_ANALYSED = 1U << 2U,
    SXML_MAP_PHASE_NAVIGATIONAL = 1U << 3U,
};

/* How many lets and pending expressions the analysis follows. */
#define SXML_NAVIGATION_TABLE_SIZE 48

typedef struct sxml_navigation_binding {
    sxml_ir_slot slot;
    sxml_ir_expression_index expression;
} sxml_navigation_binding;

typedef struct sxml_navigation_analysis {
    const sxml_ir_unit *unit;
    sxml_ir_slot focus_slot;
    sxml_navigation_binding bindings[SXML_NAVIGATION_TABLE_SIZE];
    size_t binding_count;
    sxml_ir_expression_index pending[SXML_NAVIGATION_TABLE_SIZE];
    size_t pending_count;
    /* False once a result is found that is not navigational. */
    bool is_navigational;
    /* True when a table overflowed. */
    bool is_overflowed;
} sxml_navigation_analysis;

static void sxml_navigation_push(sxml_navigation_analysis *analysis,
                                 sxml_ir_expression_index expression) {
    if (analysis->pending_count == SXML_NAVIGATION_TABLE_SIZE) {
        analysis->is_overflowed = true;
        return;
    }
    analysis->pending[analysis->pending_count] = expression;
    analysis->pending_count += 1;
}

/* An atom in a result position: "." is navigational, a slot bound by a
   let of the body is what it is bound to, anything else is not. */
static void sxml_navigation_follow_atom(sxml_navigation_analysis *analysis,
                                        sxml_ir_atom atom) {
    if (atom.atom_kind == SXML_IR_ATOM_KIND_SLOT) {
        if (analysis->focus_slot.value != 0 &&
            atom.slot.value == analysis->focus_slot.value) {
            return;
        }
        for (size_t binding_index = 0; binding_index < analysis->binding_count;
             binding_index += 1) {
            if (analysis->bindings[binding_index].slot.value == atom.slot.value) {
                sxml_navigation_push(analysis,
                                     analysis->bindings[binding_index].expression);
                return;
            }
        }
    }
    analysis->is_navigational = false;
}

static void sxml_navigation_step(sxml_navigation_analysis *analysis,
                                 const sxml_ir_expression *expression) {
    const sxml_ir_expression_kind kind = expression->expression_kind;
    if (kind == SXML_IR_EXPRESSION_KIND_STEP ||
        kind == SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER) {
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_MAP) {
        if ((expression->map.flags &
             (SXML_IR_MAP_REQUIRES_NODES | SXML_IR_MAP_IS_AXIS_STEP)) == 0) {
            analysis->is_navigational = false;
        }
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL) {
        /* fn:root of an absolute path "/" (section 4.7.1). */
        const sxml_ir_function_target target = expression->static_call.target;
        if (target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE ||
            !sxml_byte_view_equals(target.native_function->local_name,
                                   SXML_BYTE_VIEW_FROM_LITERAL("root"))) {
            analysis->is_navigational = false;
        }
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_ATOM) {
        sxml_navigation_follow_atom(analysis, expression->atom);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_LET) {
        if (analysis->binding_count == SXML_NAVIGATION_TABLE_SIZE) {
            analysis->is_overflowed = true;
            return;
        }
        analysis->bindings[analysis->binding_count] = (sxml_navigation_binding){
            .slot = expression->let.variable,
            .expression = expression->let.bound_expression};
        analysis->binding_count += 1;
        sxml_navigation_push(analysis, expression->let.body);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_CONDITIONAL) {
        sxml_navigation_push(analysis, expression->conditional.then_branch);
        sxml_navigation_push(analysis, expression->conditional.else_branch);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_FILTER) {
        sxml_navigation_follow_atom(analysis, expression->filter.input);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_TREAT) {
        sxml_navigation_follow_atom(analysis, expression->type_test.value);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_BINARY &&
        (expression->binary.operator == SXML_IR_BINARY_OPERATOR_UNION ||
         expression->binary.operator == SXML_IR_BINARY_OPERATOR_INTERSECT ||
         expression->binary.operator == SXML_IR_BINARY_OPERATOR_EXCEPT)) {
        sxml_navigation_follow_atom(analysis, expression->binary.left_operand);
        sxml_navigation_follow_atom(analysis, expression->binary.right_operand);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_SEQUENCE) {
        const sxml_ir_atom_view parts =
            sxml_ir_unit_get_atoms(analysis->unit, expression->sequence);
        for (size_t part_index = 0; part_index < parts.atom_count; part_index += 1) {
            sxml_navigation_follow_atom(analysis, parts.atoms[part_index]);
        }
        return;
    }
    analysis->is_navigational = false;
}

/* Whether the body of the path MAP map, of the top task's function, is a
   navigational expression. */
static bool sxml_path_body_is_navigational(const sxml_ir_unit *unit,
                                           const sxml_ir_map *map) {
    sxml_navigation_analysis analysis = {.unit = unit,
                                         .focus_slot = map->focus.context_value,
                                         .binding_count = 0,
                                         .pending_count = 0,
                                         .is_navigational = true,
                                         .is_overflowed = false};
    sxml_navigation_push(&analysis, map->body);
    while (analysis.pending_count > 0 && analysis.is_navigational &&
           !analysis.is_overflowed) {
        analysis.pending_count -= 1;
        sxml_navigation_step(&analysis, sxml_ir_unit_get_expression(
                                            unit, analysis.pending[analysis.pending_count]));
    }
    return analysis.is_navigational || analysis.is_overflowed;
}

static const sxml_static_error sxml_selector_focus_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPDY0002"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A step that selects from a JNode is evaluated with an absent focus, "
        "and this one depends on the focus (XPath 4.0, sections 4.7.3 and "
        "4.7.5.4)"),
};

/* The children of json_node whose ·jkey· is atomic-equal to an item of
   selector (owned; atomized here), in document order (section 4.7.5.4). */
typedef struct sxml_json_selection {
    sxml_item json_node;
    sxml_sequence selector;
} sxml_json_selection;

static sxml_status sxml_select_json_children(sxml_dynamic_context *context,
                                             sxml_json_selection selection,
                                             sxml_sequence *result) {
    sxml_sequence keys = sxml_sequence_empty();
    sxml_status status = sxml_machine_atomize(context, selection.selector, &keys);
    sxml_sequence_release(selection.selector);
    uint64_t key_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_count(keys, context->error_record, &key_count);
    }
    sxml_json_node_description description;
    if (status == SXML_STATUS_OK) {
        status = sxml_json_node_describe(selection.json_node, &description);
    }
    sxml_sequence_builder *builder = NULL;
    if (status == SXML_STATUS_OK && key_count > 0 && description.child_count > 0) {
        status = sxml_sequence_builder_create(
            context->allocator,
            &(sxml_sequence_builder_configuration){.item_heap = context->item_heap},
            &builder);
    }
    for (uint64_t child_index = 0;
         status == SXML_STATUS_OK && builder != NULL && child_index < description.child_count;
         child_index += 1) {
        sxml_item child = {.representation = 0};
        status = sxml_json_node_make_child(
            context->item_heap,
            (sxml_json_child_request){.json_node = selection.json_node,
                                      .child_index = child_index},
            &child);
        sxml_json_node_description child_description;
        if (status == SXML_STATUS_OK) {
            status = sxml_json_node_describe(child, &child_description);
        }
        bool is_selected = false;
        sxml_sequence_iterator iterator = sxml_sequence_iterator_start(keys);
        while (status == SXML_STATUS_OK && !is_selected) {
            sxml_iteration_step key_step;
            status = sxml_sequence_iterator_next(&iterator, context->error_record, &key_step);
            if (status != SXML_STATUS_OK || !key_step.has_item) {
                break;
            }
            is_selected = sxml_atomic_item_is_atomic_equal(key_step.item,
                                                           child_description.json_key);
        }
        if (status == SXML_STATUS_OK && is_selected) {
            status = sxml_sequence_builder_append_item(builder, child);
        }
        sxml_item_release(child);
    }
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK && builder != NULL) {
        status = sxml_sequence_builder_finish(builder, &value);
    }
    sxml_sequence_builder_destroy(builder);
    sxml_sequence_release(keys);
    if (status == SXML_STATUS_OK) {
        *result = value;
    }
    return status;
}

/* Whether a loop has run out of items. */
typedef struct sxml_loop_progress {
    bool is_done;
} sxml_loop_progress;

/* Moves the loop on top to its next item: binds it and pushes body, or
   sets progress->is_done. */
typedef struct sxml_loop_advance {
    sxml_ir_focus focus;
    sxml_ir_expression_index body;
    /* A path's MAP: every item must be a node (XPTY0004), and a JNode
       may select by the value of body (see "Selectors over JNodes");
       NULL for other loops. */
    const sxml_ir_map *path_map;
    /* True for the body of a delivering MAP (D166). */
    bool delivers_content;
    bool feeds_parent_map;
} sxml_loop_advance;

static sxml_status sxml_loop_advance_focus(sxml_dynamic_context *context,
                                           sxml_loop_advance advance,
                                           sxml_loop_progress *progress) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_loop_state *loop = &task->details.loop;
    sxml_iteration_step step;
    sxml_status status =
        sxml_sequence_iterator_next(&loop->iterator, context->error_record, &step);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    progress->is_done = !step.has_item;
    if (progress->is_done) {
        return SXML_STATUS_OK;
    }
    const sxml_ir_map *path_map = advance.path_map;
    if (path_map != NULL && !sxml_item_is_generic_node(step.item)) {
        return sxml_error_record_report(context->error_record,
                                        &sxml_path_operand_error);
    }
    if (path_map != NULL &&
        sxml_item_get_kind(step.item) == SXML_ITEM_KIND_JSON_NODE) {
        if ((task->phase & SXML_MAP_PHASE_ANALYSED) == 0) {
            task->phase |= SXML_MAP_PHASE_ANALYSED;
            if (sxml_path_body_is_navigational(task->function->unit, path_map)) {
                task->phase |= SXML_MAP_PHASE_NAVIGATIONAL;
            }
        }
        if ((task->phase & SXML_MAP_PHASE_NAVIGATIONAL) == 0) {
            /* The selector interpretation (section 4.7.3): the body must
               not depend on the focus. */
            if (advance.focus.context_value.value != 0 ||
                advance.focus.context_position.value != 0 ||
                advance.focus.context_size.value != 0) {
                return sxml_error_record_report(context->error_record,
                                                &sxml_selector_focus_error);
            }
            task->phase |= SXML_MAP_PHASE_SELECTING;
        }
    }
    loop->position += 1;
    loop->current_item = step.item;
    sxml_machine_bind_focus(context,
                            &(sxml_focus_binding){.frame_base = task->frame_base,
                                                  .focus = advance.focus,
                                                  .value = sxml_sequence_from_item(step.item),
                                                  .position = loop->position,
                                                  .size = loop->size});
    sxml_evaluator_task body =
        sxml_expression_task(task->function, task->frame_base, advance.body);
    body.delivers_content = advance.delivers_content;
    body.feeds_parent_map = advance.feeds_parent_map;
    return sxml_machine_push_operand(context, &body);
}

/*
 * The left operand of "/" (XPath 4.0, section 4.7.3): maps and arrays in
 * the input of the path's MAP are converted to JNodes as if by fn:jtree,
 * each the root of a JTree of its own. Replaces loop->input when there are
 * any and restarts its iterator.
 */
static sxml_status sxml_loop_convert_to_json_nodes(sxml_dynamic_context *context,
                                                   sxml_loop_state *loop) {
    sxml_stored_node_span nodes;
    if (sxml_is_integer_range(loop->input) ||
        sxml_sequence_read_stored_node_span(loop->input, &nodes)) {
        /* Integers or XNodes only (and possibly very many). */
        return SXML_STATUS_OK;
    }
    sxml_sequence_builder *builder = NULL;
    sxml_status status = SXML_STATUS_OK;
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(loop->input);
    uint64_t item_index = 0;
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        const sxml_item_kind kind = sxml_item_get_kind(step.item);
        const bool is_collection =
            kind == SXML_ITEM_KIND_MAP || kind == SXML_ITEM_KIND_ARRAY;
        if (is_collection && builder == NULL) {
            status = sxml_sequence_builder_create(
                context->allocator,
                &(sxml_sequence_builder_configuration){.item_heap = context->item_heap},
                &builder);
            for (uint64_t earlier_index = 0;
                 status == SXML_STATUS_OK && earlier_index < item_index;
                 earlier_index += 1) {
                sxml_item earlier = {.representation = 0};
                status = sxml_sequence_get_item(
                    loop->input,
                    (sxml_item_request){.item_index = earlier_index,
                                        .error_record = context->error_record},
                    &earlier);
                if (status == SXML_STATUS_OK) {
                    status = sxml_sequence_builder_append_item(builder, earlier);
                }
            }
        }
        if (status == SXML_STATUS_OK && is_collection) {
            sxml_item root = {.representation = 0};
            status = sxml_json_node_make_root(context->item_heap,
                                              sxml_sequence_from_item(step.item), &root);
            if (status == SXML_STATUS_OK) {
                status = sxml_sequence_builder_append_item(builder, root);
                sxml_item_release(root);
            }
        } else if (status == SXML_STATUS_OK && builder != NULL) {
            status = sxml_sequence_builder_append_item(builder, step.item);
        }
        item_index += 1;
    }
    sxml_sequence converted = sxml_sequence_empty();
    if (status == SXML_STATUS_OK && builder != NULL) {
        status = sxml_sequence_builder_finish(builder, &converted);
        if (status == SXML_STATUS_OK) {
            sxml_sequence_release(loop->input);
            loop->input = converted;
            loop->iterator = sxml_sequence_iterator_start(loop->input);
        }
    }
    sxml_sequence_builder_destroy(builder);
    return status;
}

/* MAP (XPath 4.0, editor's draft of 13 October 2026, sections 4.7.3 and 4.21). */
/* Whether the body of the MAP task delivers (D166): when the MAP does,
   except for a path's MAP, whose body's value may select JNodes. */
static bool sxml_map_body_delivers(const sxml_evaluator_task *task, const sxml_ir_map *map) {
    return task->delivers_content && (map->flags & SXML_IR_MAP_REQUIRES_NODES) == 0;
}

/* Whether sxml_map_step_at_once took the MAP. */
typedef struct sxml_map_at_once {
    bool is_handled;
} sxml_map_at_once;

static sxml_status sxml_axis_value(sxml_dynamic_context *context,
                                  const sxml_ir_expression *body, sxml_sequence input,
                                  sxml_sequence *value) {
    const sxml_ir_step *step = &body->step;
    return sxml_evaluator_make_step_value(
        context, &(sxml_step_request){.origin = input, .axis = step->axis,
            .node_test = step->node_test,
            .has_qualified_name_test = step->has_qualified_name_test,
            .is_xnode_type_test = step->is_xnode_type_test,
            .error_record = context->error_record, .maximum_node_count = body->item_demand},
        value);
}

/*
 * The MAP of a path "E1/E2" whose E2 is one axis step from the focus value
 * (XPath 4.0, section 4.7.3), over XNodes only: the step from all of them
 * at once (sxml_evaluator_make_step_value takes several origins and gives
 * their nodes in document order), instead of a task per item. The
 * DOCUMENT_ORDER after a path's MAP makes both the same value. Charges the
 * two steps per item the body tasks would have taken, so step counts do
 * not change (D89, D224). A JNode or another item goes the usual way,
 * which raises the path's errors.
 */
static sxml_status sxml_map_step_at_once(sxml_dynamic_context *context,
                                         const sxml_ir_expression *body,
                                         sxml_map_at_once *outcome) {
    const sxml_sequence input = sxml_machine_top(context)->details.loop.input;
    outcome->is_handled = false;
    uint64_t item_count = 0;
    sxml_stored_node_span nodes;
    if (sxml_sequence_read_stored_node_span(input, &nodes)) {
        item_count = nodes.count;
    } else {
        sxml_sequence_iterator iterator = sxml_sequence_iterator_start(input);
        for (;;) {
            sxml_iteration_step item;
            const sxml_status status =
                sxml_sequence_iterator_next(&iterator, context->error_record, &item);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (!item.has_item) {
                break;
            }
            if (sxml_item_get_representation(item.item) != SXML_ITEM_REPRESENTATION_NODE) {
                return SXML_STATUS_OK;
            }
            item_count += 1;
        }
    }
    outcome->is_handled = true;
    sxml_status status = sxml_dynamic_context_charge_steps(context, 2 * item_count);
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_axis_value(context, body, input, &value);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_machine_finish(context, value);
}

static sxml_status sxml_try_fused_map(sxml_dynamic_context *context,
                                     const sxml_ir_map *map, bool *handled);

static bool sxml_machine_peek_atom(sxml_dynamic_context *context, sxml_ir_atom atom,
                                  sxml_sequence *value);

static sxml_status sxml_try_scalar_loop(sxml_dynamic_context *context,
                                       const sxml_scalar_loop_request *request, bool *handled) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    *handled = false;
    if (task->delivers_content || task->input_cursor != NULL || task->output_cursor != NULL ||
        task->details.loop.item_demand != 0) {
        return SXML_STATUS_OK;
    }
    sxml_sequence result;
    sxml_status status =
        sxml_evaluate_scalar_loop(context, task->function, request, sxml_machine_peek_atom, &result, handled);
    if (status == SXML_STATUS_OK && !*handled && request->operation == SXML_SCALAR_LOOP_MAP) {
        status = sxml_evaluate_attribute_string_projection(context, task->function, request, &result, handled);
    }
    return status == SXML_STATUS_OK && *handled ? sxml_machine_finish(context, result) : status;
}

static sxml_status sxml_machine_step_map(sxml_dynamic_context *context,
                                         const sxml_ir_map *map) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_status status = SXML_STATUS_OK;
    if (task->phase == 0) {
        status = sxml_loop_start(
            context, (sxml_loop_input){.input = map->input,
                                       .needs_size = map->focus.context_size.value != 0});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        task = sxml_machine_top(context);
        if ((map->flags & SXML_IR_MAP_REQUIRES_NODES) != 0) {
            status = sxml_loop_convert_to_json_nodes(context, &task->details.loop);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        status = sxml_loop_take_demand(context, map);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        task = sxml_machine_top(context);
        if ((map->flags & SXML_IR_MAP_ALLOWING_EMPTY) != 0 &&
            sxml_sequence_get_representation(task->details.loop.input) ==
                SXML_SEQUENCE_REPRESENTATION_EMPTY) {
            /* XQuery "allowing empty": the body once, with the empty
               sequence and position 0. */
            sxml_machine_bind_focus(
                context, &(sxml_focus_binding){.frame_base = task->frame_base,
                                               .focus = map->focus,
                                               .value = sxml_sequence_empty(),
                                               .position = 0,
                                               .size = 0});
            sxml_evaluator_task body =
                sxml_expression_task(task->function, task->frame_base, map->body);
            body.delivers_content = sxml_map_body_delivers(task, map);
            return sxml_machine_push_operand(context, &body);
        }
        const sxml_ir_expression *body =
            sxml_ir_unit_get_expression(task->function->unit, map->body);
        if (sxml_ir_map_is_axis_step(map, body)) {
            sxml_map_at_once at_once = {.is_handled = false};
            status = sxml_map_step_at_once(context, body, &at_once);
            if (status != SXML_STATUS_OK || at_once.is_handled) {
                return status;
            }
            task = sxml_machine_top(context);
        }
        const bool reads_all = map->flags == 0 && !task->delivers_content &&
            task->input_cursor == NULL && task->output_cursor == NULL &&
            task->details.loop.item_demand == 0;
        if (reads_all && !task->feeds_parent_map && body->expression_kind == SXML_IR_EXPRESSION_KIND_CAST &&
            body->deferred_input.value == 0 && body->cast.value.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
            body->cast.value.slot.value == map->focus.context_value.value) {
            sxml_sequence converted;
            if (sxml_evaluator_convert_numeric_nodes(context,
                    &(sxml_numeric_node_conversion){.input = task->details.loop.input,
                        .type = {.item_type = body->cast.target_type,
                                 .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}}, &converted)) {
                return sxml_machine_finish(context, converted);
            }
        }
        if (reads_all && !task->feeds_parent_map && body->expression_kind == SXML_IR_EXPRESSION_KIND_ATOM &&
            body->deferred_input.value == 0 && body->atom.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
            body->atom.slot.value == map->focus.context_value.value) {
            uint64_t stored_count;
            uint64_t budget;
            const sxml_sequence input = task->details.loop.input;
            if (sxml_sequence_read_stored_count(input, &stored_count) &&
                sxml_dynamic_context_plan_budget(context, &budget)) {
                sxml_sequence_retain(input);
                return sxml_machine_finish(context, input);
            }
        }
        if (reads_all && !task->feeds_parent_map &&
            (body->expression_kind == SXML_IR_EXPRESSION_KIND_LET ||
             body->expression_kind == SXML_IR_EXPRESSION_KIND_BINARY ||
             body->expression_kind == SXML_IR_EXPRESSION_KIND_UNARY)) {
            bool handled;
            status = sxml_try_scalar_loop(context,
                &(sxml_scalar_loop_request){.operation = SXML_SCALAR_LOOP_MAP,
                    .input = task->details.loop.input, .focus = map->focus, .body = map->body},
                &handled);
            if (status != SXML_STATUS_OK || handled) {
                return status;
            }
        }
        if (reads_all && (body->expression_kind == SXML_IR_EXPRESSION_KIND_LET ||
                          body->expression_kind == SXML_IR_EXPRESSION_KIND_CONDITIONAL)) {
            bool handled;
            status = sxml_try_fused_map(context, map, &handled);
            if (handled || status != SXML_STATUS_OK) {
                return status;
            }
        }
    } else {
        sxml_sequence value = sxml_machine_take_value(context);
        if ((task->phase & SXML_MAP_PHASE_SELECTING) != 0) {
            task->phase &= ~(uint32_t)SXML_MAP_PHASE_SELECTING;
            sxml_sequence selected = sxml_sequence_empty();
            status = sxml_select_json_children(
                context,
                (sxml_json_selection){.json_node = task->details.loop.current_item,
                                      .selector = value},
                &selected);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            value = selected;
        }
        status = sxml_loop_append(context, &task->details.loop, value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (sxml_loop_has_enough(&task->details.loop)) {
            return sxml_loop_finish(context);
        }
    }
    sxml_loop_progress progress = {.is_done = false};
    status = sxml_loop_advance_focus(
        context,
        (sxml_loop_advance){.focus = map->focus,
                            .body = map->body,
                            .path_map = (map->flags & SXML_IR_MAP_REQUIRES_NODES) != 0
                                            ? map
                                            : NULL,
                            .delivers_content = sxml_map_body_delivers(task, map),
                            .feeds_parent_map = map->flags == 0 && !task->delivers_content &&
                                                task->input_cursor == NULL && task->output_cursor == NULL &&
                                                task->details.loop.item_demand == 0},
        &progress);
    if (status == SXML_STATUS_OK && progress.is_done) {
        status = sxml_loop_finish(context);
    }
    return status;
}

/* Whether a predicate value selects the item at position (XPath 4.0,
   section 4.4.1): a numeric singleton by equality with the position,
   anything else by its effective boolean value. */
typedef struct sxml_predicate_test {
    sxml_sequence value;
    uint64_t position;
} sxml_predicate_test;

typedef struct sxml_predicate_outcome {
    bool selects;
} sxml_predicate_outcome;

static const sxml_static_error sxml_numeric_predicate_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FORG0006"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A predicate value starts with a number but is not a sequence of "
        "numbers (XPath 4.0, section 4.4.1)"),
};

/* The predicate truth value of two or more items, the first numeric
   (XPath 4.0, section 4.4.1): every item must be numeric (FORG0006), and
   the item at position is selected when one of them equals position. An
   integer range is decided from its bounds. */
static sxml_status sxml_numeric_predicate_selects(sxml_dynamic_context *context,
                                                  sxml_predicate_test test,
                                                  sxml_predicate_outcome *outcome) {
    outcome->selects = false;
    if (sxml_sequence_get_representation(test.value) ==
        SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE) {
        sxml_item head = {.representation = 0};
        uint64_t item_count = 0;
        sxml_status status = sxml_sequence_get_item(
            test.value, (sxml_item_request){.item_index = 0, .error_record = context->error_record},
            &head);
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_count(test.value, context->error_record, &item_count);
        }
        if (status == SXML_STATUS_OK && head.payload.integer <= 0) {
            const uint64_t below_one = (uint64_t)1 - (uint64_t)head.payload.integer;
            outcome->selects = item_count > below_one &&
                               test.position <= item_count - below_one;
        } else if (status == SXML_STATUS_OK) {
            const uint64_t first_position = (uint64_t)head.payload.integer;
            outcome->selects = test.position >= first_position &&
                               test.position - first_position < item_count;
        }
        return status;
    }
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(test.value);
    for (;;) {
        sxml_iteration_step step;
        sxml_status status =
            sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            return status;
        }
        if (!sxml_atomic_item_is_numeric(step.item)) {
            return sxml_error_record_report(context->error_record,
                                            &sxml_numeric_predicate_error);
        }
        if (outcome->selects) {
            continue;
        }
        if (sxml_item_get_representation(step.item) == SXML_ITEM_REPRESENTATION_INTEGER) {
            outcome->selects = step.item.payload.integer >= 0 &&
                               (uint64_t)step.item.payload.integer == test.position;
            continue;
        }
        sxml_sequence equal = sxml_sequence_empty();
        status = sxml_operator_make_value_comparison(
            context->item_heap,
            &(sxml_comparison_request){
                .comparison_operator = SXML_COMPARISON_OPERATOR_EQUAL,
                .left_operand = sxml_sequence_from_item(step.item),
                .right_operand = sxml_sequence_from_item(
                    sxml_atomic_item_from_integer((int64_t)test.position)),
                .implicit_timezone_offset_minutes = 0,
                .namespace_bindings = {.namespace_bindings = NULL,
                                       .namespace_binding_count = 0},
                .error_record = context->error_record},
            &equal);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        outcome->selects = equal.content.payload.integer != 0;
        sxml_sequence_release(equal);
    }
}

static sxml_status sxml_predicate_selects(sxml_dynamic_context *context,
                                          sxml_predicate_test test,
                                          sxml_predicate_outcome *outcome) {
    bool *selects = &outcome->selects;
    const sxml_item first = test.value.content;
    const sxml_sequence_representation representation =
        sxml_sequence_get_representation(test.value);
    if (representation != SXML_SEQUENCE_REPRESENTATION_EMPTY &&
        representation != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        sxml_item head = {.representation = 0};
        sxml_status status = sxml_sequence_get_item(
            test.value, (sxml_item_request){.item_index = 0, .error_record = context->error_record},
            &head);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (sxml_atomic_item_is_numeric(head)) {
            return sxml_numeric_predicate_selects(context, test, outcome);
        }
    }
    if (representation == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_atomic_item_is_numeric(first)) {
        if (sxml_item_get_representation(first) == SXML_ITEM_REPRESENTATION_INTEGER) {
            *selects = first.payload.integer >= 0 &&
                       (uint64_t)first.payload.integer == test.position;
            return SXML_STATUS_OK;
        }
        sxml_sequence equal = sxml_sequence_empty();
        sxml_status status = sxml_operator_make_value_comparison(
            context->item_heap,
            &(sxml_comparison_request){
                .comparison_operator = SXML_COMPARISON_OPERATOR_EQUAL,
                .left_operand = test.value,
                .right_operand = sxml_sequence_from_item(
                    sxml_atomic_item_from_integer((int64_t)test.position)),
                .implicit_timezone_offset_minutes = 0,
                .namespace_bindings = {.namespace_bindings = NULL,
                                       .namespace_binding_count = 0},
                .error_record = context->error_record},
            &equal);
        if (status == SXML_STATUS_OK) {
            *selects = equal.content.payload.integer != 0;
            sxml_sequence_release(equal);
        }
        return status;
    }
    sxml_effective_boolean_value effective_boolean_value;
    sxml_status status = sxml_evaluator_compute_effective_boolean_value(
        test.value, context->error_record, &effective_boolean_value);
    if (status == SXML_STATUS_OK) {
        *selects = effective_boolean_value.is_true;
    }
    return status;
}

/* A FILTER whose predicate is a constant: [2] picks one item without
   looking at the others. */
typedef struct sxml_constant_filter {
    bool is_handled;
} sxml_constant_filter;

static sxml_status sxml_filter_by_constant(sxml_dynamic_context *context,
                                           sxml_sequence predicate_value,
                                           sxml_constant_filter *filter) {
    filter->is_handled = true;
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_sequence input = task->details.loop.input;
    const sxml_item first = predicate_value.content;
    if (sxml_sequence_get_representation(predicate_value) ==
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_item_get_representation(first) == SXML_ITEM_REPRESENTATION_INTEGER) {
        sxml_sequence value = sxml_sequence_empty();
        if (first.payload.integer >= 1) {
            sxml_item item = {.representation = 0};
            sxml_status status = sxml_sequence_get_item(
                input,
                (sxml_item_request){.item_index = (uint64_t)first.payload.integer - 1,
                                    .error_record = context->error_record},
                &item);
            if (status == SXML_STATUS_OK) {
                sxml_item_retain(item);
                value = sxml_sequence_from_item(item);
            } else if (status != SXML_STATUS_INDEX_OUT_OF_RANGE) {
                return status;
            }
        }
        return sxml_machine_finish(context, value);
    }
    if (sxml_sequence_get_representation(predicate_value) ==
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_atomic_item_is_numeric(first)) {
        /* Another number: compared with every position by the loop. */
        filter->is_handled = false;
        return SXML_STATUS_OK;
    }
    sxml_effective_boolean_value effective_boolean_value;
    sxml_status status = sxml_evaluator_compute_effective_boolean_value(
        predicate_value, context->error_record, &effective_boolean_value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_sequence value = sxml_sequence_empty();
    if (effective_boolean_value.is_true) {
        sxml_sequence_retain(input);
        value = input;
    }
    return sxml_machine_finish(context, value);
}

/* The positions a positional predicate selects, from 1, both included;
   none when last_position < first_position. */
typedef struct sxml_position_interval {
    int64_t first_position;
    int64_t last_position;
} sxml_position_interval;

/* How the context position compares with the other operand. */
typedef enum sxml_position_order {
    SXML_POSITION_ORDER_EQUAL,
    SXML_POSITION_ORDER_LESS,
    SXML_POSITION_ORDER_LESS_OR_EQUAL,
    SXML_POSITION_ORDER_GREATER,
    SXML_POSITION_ORDER_GREATER_OR_EQUAL,
} sxml_position_order;

/* A comparison of the context position, read with the position on the
   left: 3 < position() is position() > 3. */
typedef struct sxml_position_comparison {
    sxml_position_order order;
    /* A general comparison (existential); otherwise a value comparison. */
    bool is_general;
} sxml_position_comparison;

/* One order comparison operator: its order with the position on the left
   and on the right. */
typedef struct sxml_position_operator {
    sxml_ir_binary_operator binary_operator;
    sxml_position_order order_from_left;
    sxml_position_order order_from_right;
    bool is_general;
} sxml_position_operator;

static const sxml_position_operator sxml_position_operators[] = {
    {SXML_IR_BINARY_OPERATOR_VALUE_EQUAL, SXML_POSITION_ORDER_EQUAL, SXML_POSITION_ORDER_EQUAL,
     false},
    {SXML_IR_BINARY_OPERATOR_VALUE_LESS, SXML_POSITION_ORDER_LESS, SXML_POSITION_ORDER_GREATER,
     false},
    {SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL, SXML_POSITION_ORDER_LESS_OR_EQUAL,
     SXML_POSITION_ORDER_GREATER_OR_EQUAL, false},
    {SXML_IR_BINARY_OPERATOR_VALUE_GREATER, SXML_POSITION_ORDER_GREATER, SXML_POSITION_ORDER_LESS,
     false},
    {SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL, SXML_POSITION_ORDER_GREATER_OR_EQUAL,
     SXML_POSITION_ORDER_LESS_OR_EQUAL, false},
    {SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL, SXML_POSITION_ORDER_EQUAL, SXML_POSITION_ORDER_EQUAL,
     true},
    {SXML_IR_BINARY_OPERATOR_GENERAL_LESS, SXML_POSITION_ORDER_LESS, SXML_POSITION_ORDER_GREATER,
     true},
    {SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL, SXML_POSITION_ORDER_LESS_OR_EQUAL,
     SXML_POSITION_ORDER_GREATER_OR_EQUAL, true},
    {SXML_IR_BINARY_OPERATOR_GENERAL_GREATER, SXML_POSITION_ORDER_GREATER,
     SXML_POSITION_ORDER_LESS, true},
    {SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL, SXML_POSITION_ORDER_GREATER_OR_EQUAL,
     SXML_POSITION_ORDER_LESS_OR_EQUAL, true},
};

/* Reads binary_operator as a comparison of the position; false for an
   operator that is no order comparison (ne, !=, node comparisons, ...). */
typedef struct sxml_position_operand {
    sxml_ir_binary_operator binary_operator;
    bool is_position_left;
} sxml_position_operand;

static bool sxml_position_comparison_read(sxml_position_operand operand,
                                          sxml_position_comparison *comparison) {
    for (size_t operator_index = 0;
         operator_index < sizeof(sxml_position_operators) / sizeof(sxml_position_operators[0]);
         operator_index += 1) {
        const sxml_position_operator *row = &sxml_position_operators[operator_index];
        if (row->binary_operator == operand.binary_operator) {
            *comparison = (sxml_position_comparison){
                .order = operand.is_position_left ? row->order_from_left : row->order_from_right,
                .is_general = row->is_general};
            return true;
        }
    }
    return false;
}

/* The positions p with "p comparison bound" (XPath 4.0, 4.11.1 and
   4.11.2 on xs:integer operands): lowest and highest are the least and
   greatest integers of the other operand (equal for one integer); a
   general comparison is true when it holds for one of them. */
typedef struct sxml_position_bounds {
    int64_t lowest;
    int64_t highest;
} sxml_position_bounds;

static sxml_position_interval sxml_position_interval_of(sxml_position_comparison comparison,
                                                        sxml_position_bounds bounds) {
    const sxml_position_interval none = {.first_position = 1, .last_position = 0};
    switch (comparison.order) {
    case SXML_POSITION_ORDER_EQUAL:
        return (sxml_position_interval){.first_position = bounds.lowest,
                                        .last_position = bounds.highest};
    case SXML_POSITION_ORDER_LESS:
        return bounds.highest <= 1 ? none
                                   : (sxml_position_interval){.first_position = 1,
                                                              .last_position =
                                                                  bounds.highest - 1};
    case SXML_POSITION_ORDER_LESS_OR_EQUAL:
        return (sxml_position_interval){.first_position = 1, .last_position = bounds.highest};
    case SXML_POSITION_ORDER_GREATER:
        return bounds.lowest == INT64_MAX
                   ? none
                   : (sxml_position_interval){.first_position = bounds.lowest + 1,
                                              .last_position = INT64_MAX};
    case SXML_POSITION_ORDER_GREATER_OR_EQUAL:
        return (sxml_position_interval){.first_position = bounds.lowest,
                                        .last_position = INT64_MAX};
    }
    return none;
}

/* Whether a FILTER is a positional filter, and the positions it selects. */
typedef struct sxml_positional_filter {
    bool is_positional;
    sxml_position_interval positions;
} sxml_positional_filter;

/* The value of an atom that the FILTER does not bind, borrowed; false
   when it is not bound yet (the loop reports that as before). */
static bool sxml_machine_peek_atom(sxml_dynamic_context *context, sxml_ir_atom atom,
                                        sxml_sequence *value) {
    if (atom.atom_kind == SXML_IR_ATOM_KIND_CONSTANT) {
        *value = sxml_ir_unit_get_constant(sxml_machine_top(context)->function->unit,
                                           atom.constant);
        return true;
    }
    const sxml_evaluator_slot *slot = NULL;
    if (sxml_machine_find_slot(context, atom, &slot) != SXML_STATUS_OK || slot == NULL ||
        slot->slot_state != SXML_EVALUATOR_SLOT_STATE_BOUND) {
        return false;
    }
    *value = slot->value;
    return true;
}

static const sxml_ir_expression *sxml_past_global_reads(sxml_dynamic_context *context,
                                                        const sxml_ir_function *function,
                                                        sxml_ir_expression_index *index);

/*
 * Recognizes a positional filter (glossary `positional_filter`): a FILTER
 * whose predicate compares the context position with an atom the FILTER
 * does not bind per item (a constant, variable, global or context size),
 * as $s[position() > 1], $s[position() = last()] and, with the range
 * hoisted out of the predicate (D224), $s[position() = $n to $m].
 * The other operand must be the empty sequence, one inline xs:integer or,
 * for a general comparison, an integer range; anything else (a double, an
 * untyped value, a type error) is left to the loop, which raises what the
 * comparison raises.
 */
static void sxml_filter_find_positions(sxml_dynamic_context *context,
                                       const sxml_ir_filter *filter,
                                       sxml_positional_filter *positional) {
    positional->is_positional = false;
    const sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_ir_expression_index predicate_index = filter->predicate;
    const sxml_ir_expression *predicate =
        sxml_past_global_reads(context, task->function, &predicate_index);
    const sxml_ir_slot position_slot = filter->focus.context_position;
    if (predicate->expression_kind != SXML_IR_EXPRESSION_KIND_BINARY || position_slot.value == 0 ||
        filter->index.key.value != 0) {
        return;
    }
    const sxml_ir_binary *binary = &predicate->binary;
    const bool is_position_left = binary->left_operand.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
                                  binary->left_operand.slot.value == position_slot.value;
    const bool is_position_right = binary->right_operand.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
                                   binary->right_operand.slot.value == position_slot.value;
    if (is_position_left == is_position_right) {
        return;
    }
    const sxml_ir_atom other = is_position_left ? binary->right_operand : binary->left_operand;
    if (other.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
        other.slot.value == filter->focus.context_value.value) {
        return;
    }
    sxml_position_comparison comparison;
    sxml_sequence value = sxml_sequence_empty();
    if (!sxml_position_comparison_read(
            (sxml_position_operand){.binary_operator = binary->operator,
                                    .is_position_left = is_position_left},
            &comparison)) {
        return;
    }
    if (other.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
        other.slot.value == filter->focus.context_size.value) {
        const uint64_t size = task->details.loop.size;
        if (size > INT64_MAX) {
            return;
        }
        value = sxml_sequence_from_item(sxml_atomic_item_from_integer((int64_t)size));
    } else if (!sxml_machine_peek_atom(context, other, &value)) {
        return;
    }
    const sxml_sequence_representation representation = sxml_sequence_get_representation(value);
    sxml_position_bounds bounds = {.lowest = 0, .highest = 0};
    if (representation == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        /* A comparison with () is false or (): no position is selected. */
        *positional = (sxml_positional_filter){
            .is_positional = true, .positions = {.first_position = 1, .last_position = 0}};
        return;
    }
    if (representation == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_item_get_representation(value.content) == SXML_ITEM_REPRESENTATION_INTEGER) {
        bounds = (sxml_position_bounds){.lowest = value.content.payload.integer,
                                        .highest = value.content.payload.integer};
    } else if (comparison.is_general &&
               (representation == SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE ||
                representation == SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE)) {
        uint64_t item_count = 0;
        sxml_item first = {.representation = 0};
        sxml_item last = {.representation = 0};
        if (sxml_sequence_count(value, NULL, &item_count) != SXML_STATUS_OK ||
            sxml_sequence_get_item(value, (sxml_item_request){.item_index = 0, .error_record = NULL},
                                   &first) != SXML_STATUS_OK ||
            sxml_sequence_get_item(
                value, (sxml_item_request){.item_index = item_count - 1, .error_record = NULL},
                &last) != SXML_STATUS_OK) {
            return;
        }
        const int64_t first_integer = first.payload.integer;
        const int64_t last_integer = last.payload.integer;
        bounds = (sxml_position_bounds){
            .lowest = first_integer < last_integer ? first_integer : last_integer,
            .highest = first_integer < last_integer ? last_integer : first_integer};
    } else {
        return;
    }
    *positional = (sxml_positional_filter){
        .is_positional = true, .positions = sxml_position_interval_of(comparison, bounds)};
}

/*
 * A positional filter over a stored input (a vector, a sequence slice or
 * a range) is the slice of its input at those positions, shared, not
 * copied (sxml_sequence_make_slice): one step, as the FILTER's turn.
 * The loop still reads deferred inputs item by item.
 */
typedef struct sxml_position_filter {
    bool is_handled;
} sxml_position_filter;

static sxml_status sxml_filter_finish_positions(sxml_dynamic_context *context,
                                                sxml_position_interval positions) {
    const sxml_sequence input = sxml_machine_top(context)->details.loop.input;
    const int64_t first_position = positions.first_position < 1 ? 1 : positions.first_position;
    sxml_sequence value = sxml_sequence_empty();
    if (positions.last_position >= first_position) {
        const sxml_status status = sxml_sequence_make_slice(
            context->item_heap,
            &(sxml_item_span){.input = input,
                              .first_index = (uint64_t)first_position - 1,
                              .has_end = positions.last_position != INT64_MAX,
                              .end_index = (uint64_t)positions.last_position,
                              .error_record = context->error_record},
            &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return sxml_machine_finish(context, value);
}

static sxml_status sxml_filter_try_size_relative_positions(sxml_dynamic_context *context,
    const sxml_ir_filter *filter, sxml_position_filter *outcome) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_loop_state *loop = &task->details.loop;
    if (filter->focus.context_position.value == 0 || filter->focus.context_size.value == 0 ||
        filter->index.key.value != 0 || task->delivers_content || task->input_cursor != NULL ||
        task->output_cursor != NULL || loop->item_demand != 0) {
        return SXML_STATUS_OK;
    }
    sxml_scalar_position_outcome selected;
    sxml_status status = sxml_evaluate_scalar_positions(context,
        &(sxml_scalar_position_request){.owner = task->function, .predicate = filter->predicate,
            .focus = filter->focus, .size = loop->size, .read_capture = sxml_machine_peek_atom}, &selected);
    if (status != SXML_STATUS_OK || !selected.handled) {
        return status;
    }
    outcome->is_handled = true;
    sxml_sequence parts[2] = {0};
    for (size_t i = 0; status == SXML_STATUS_OK && i < selected.ranges.count; ++i) {
        const sxml_scalar_range_span span = selected.ranges.spans[i];
        status = sxml_sequence_make_slice(context->item_heap, &(sxml_item_span){
            .input = loop->input, .first_index = span.start, .has_end = true,
            .end_index = span.start + span.count, .error_record = context->error_record}, &parts[i]);
    }
    sxml_sequence value;
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_concatenate(context->item_heap,
            (sxml_sequence_view){.sequences = parts, .sequence_count = selected.ranges.count}, &value);
    }
    for (size_t i = 0; i < selected.ranges.count; ++i) {
        sxml_sequence_release(parts[i]);
    }
    return status == SXML_STATUS_OK ? sxml_machine_finish(context, value) : status;
}

static sxml_status sxml_filter_by_positions(sxml_dynamic_context *context,
                                            const sxml_ir_filter *filter,
                                            sxml_position_filter *outcome) {
    outcome->is_handled = false;
    const sxml_sequence input = sxml_machine_top(context)->details.loop.input;
    const sxml_sequence_representation representation = sxml_sequence_get_representation(input);
    uint64_t stored_count;
    if (representation == SXML_SEQUENCE_REPRESENTATION_LAZY ||
        (representation == SXML_SEQUENCE_REPRESENTATION_CONCATENATION &&
         !sxml_sequence_read_stored_count(input, &stored_count))) {
        return SXML_STATUS_OK;
    }
    const sxml_evaluator_task *task = sxml_machine_top(context);
    if (filter->focus.context_size.value != 0 && task->details.loop.size <= INT64_MAX) {
        /* fn:last() lowers to a read of this loop's context-size slot. */
        const sxml_ir_expression *predicate =
            sxml_ir_unit_get_expression(task->function->unit, filter->predicate);
        if (predicate->expression_kind == SXML_IR_EXPRESSION_KIND_ATOM &&
            predicate->atom.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
            predicate->atom.slot.value == filter->focus.context_size.value) {
            const int64_t last = (int64_t)task->details.loop.size;
            outcome->is_handled = true;
            return sxml_filter_finish_positions(context,
                (sxml_position_interval){.first_position = last, .last_position = last});
        }
    }
    sxml_positional_filter positional = {.is_positional = false,
                                         .positions = {.first_position = 0, .last_position = 0}};
    sxml_filter_find_positions(context, filter, &positional);
    if (!positional.is_positional) {
        return sxml_filter_try_size_relative_positions(context, filter, outcome);
    }
    outcome->is_handled = true;
    return sxml_filter_finish_positions(context, positional.positions);
}

/* An integer range is represented by its ends, even when very large. */
static sxml_status sxml_predicate_range_bounds(sxml_sequence value,
                                               sxml_error_record *error_record,
                                               sxml_position_interval *positions) {
    uint64_t count = 0;
    sxml_status status = sxml_sequence_count(value, error_record, &count);
    sxml_item first = {0};
    sxml_item last = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_get_item(value, (sxml_item_request){.error_record = error_record},
                                        &first);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_get_item(value,
            (sxml_item_request){.item_index = count - 1, .error_record = error_record}, &last);
    }
    if (status == SXML_STATUS_OK) {
        const int64_t start = first.payload.integer;
        const int64_t end = last.payload.integer;
        *positions = (sxml_position_interval){.first_position = start <= end ? start : end,
                                              .last_position = start <= end ? end : start};
    }
    return status;
}

static bool sxml_is_predicate_range(sxml_sequence value) {
    const sxml_sequence_representation kind = sxml_sequence_get_representation(value);
    return kind == SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE ||
           kind == SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE;
}

/* Largest possible integer position equal to this number. Floating point
   comparisons promote the position, so at large magnitudes several adjacent
   integers may match. The next floating-point value gives a safe bound. */
static sxml_status sxml_numeric_position_demand(sxml_item item, uint64_t *demand) {
    sxml_atomic_datum datum;
    const sxml_status status = sxml_atomic_item_get_datum(item, &datum);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *demand = 1;
    if (datum.datum_kind == SXML_DATUM_KIND_INTEGER) {
        if (datum.datum_details.integer > 1) {
            *demand = (uint64_t)datum.datum_details.integer;
        }
    } else if (datum.datum_kind == SXML_DATUM_KIND_DECIMAL) {
        const sxml_decimal *decimal = sxml_atomic_item_get_decimal(item);
        if (decimal != NULL && !sxml_decimal_is_negative(decimal) &&
            sxml_decimal_is_integer(decimal)) {
            int64_t position = 0;
            if (sxml_decimal_to_integer(decimal, &position) != SXML_STATUS_OK) {
                *demand = INT64_MAX;
            } else if (position > 1) {
                *demand = (uint64_t)position;
            }
        }
    } else if (datum.datum_kind == SXML_DATUM_KIND_FLOAT ||
               datum.datum_kind == SXML_DATUM_KIND_DOUBLE) {
        const bool is_float = datum.datum_kind == SXML_DATUM_KIND_FLOAT;
        const double value = is_float ? (double)datum.datum_details.float_number
                                      : datum.datum_details.double_number;
        if (value > 1.0 && isfinite(value) && trunc(value) == value) {
            const double bound = value < (is_float ? 0x1p24 : 0x1p53) ? value
                : (is_float ? (double)nextafterf(datum.datum_details.float_number, INFINITY)
                            : nextafter(value, INFINITY));
            *demand = bound < 0x1p63 ? (uint64_t)bound : INT64_MAX;
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status sxml_prepared_predicate_demand(sxml_dynamic_context *context,
                                                  sxml_sequence value, uint64_t *demand) {
    if (sxml_is_predicate_range(value)) {
        sxml_position_interval positions;
        const sxml_status status = sxml_predicate_range_bounds(value, context->error_record,
                                                               &positions);
        if (status == SXML_STATUS_OK) {
            *demand = positions.last_position > 1 ? (uint64_t)positions.last_position : 1;
        }
        return status;
    }
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(value);
    sxml_iteration_step step;
    sxml_status status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!step.has_item || !sxml_atomic_item_is_numeric(step.item)) {
        sxml_effective_boolean_value truth;
        status = sxml_evaluator_compute_effective_boolean_value(value, context->error_record, &truth);
        if (status == SXML_STATUS_OK) {
            *demand = truth.is_true ? sxml_expression_item_demand(sxml_machine_top(context)) : 1;
        }
        return status;
    }
    *demand = 1;
    do {
        if (!sxml_atomic_item_is_numeric(step.item)) {
            return sxml_error_record_report(context->error_record, &sxml_numeric_predicate_error);
        }
        uint64_t position = 0;
        status = sxml_numeric_position_demand(step.item, &position);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (position > *demand) {
            *demand = position;
        }
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
    } while (status == SXML_STATUS_OK && step.has_item);
    return status;
}

static sxml_status sxml_make_leaf_value(sxml_dynamic_context *context,
                                        const sxml_ir_expression *expression,
                                        sxml_sequence *result);
static inline sxml_status sxml_static_leaf_value(sxml_dynamic_context *context,
                                                 const sxml_ir_static_call *static_call,
                                                 sxml_sequence *result);

/* Expression kinds sxml_make_leaf_value computes: their value needs no
   nested evaluation. */
static bool sxml_expression_kind_is_leaf(sxml_ir_expression_kind kind) {
    switch (kind) {
    case SXML_IR_EXPRESSION_KIND_ATOM:
    case SXML_IR_EXPRESSION_KIND_SEQUENCE:
    case SXML_IR_EXPRESSION_KIND_BINARY:
    case SXML_IR_EXPRESSION_KIND_UNARY:
    case SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION:
    case SXML_IR_EXPRESSION_KIND_FUNCTION_REFERENCE:
    case SXML_IR_EXPRESSION_KIND_LOOKUP:
    case SXML_IR_EXPRESSION_KIND_STEP:
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER:
    case SXML_IR_EXPRESSION_KIND_CAST:
    case SXML_IR_EXPRESSION_KIND_CASTABLE:
    case SXML_IR_EXPRESSION_KIND_INSTANCE_OF:
    case SXML_IR_EXPRESSION_KIND_TREAT:
    case SXML_IR_EXPRESSION_KIND_COERCE:
    case SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_RAISE:
        return true;
    case SXML_IR_EXPRESSION_KIND_NONE:
    case SXML_IR_EXPRESSION_KIND_LET:
    case SXML_IR_EXPRESSION_KIND_CONDITIONAL:
    case SXML_IR_EXPRESSION_KIND_STATIC_CALL:
    case SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL:
    case SXML_IR_EXPRESSION_KIND_MAP:
    case SXML_IR_EXPRESSION_KIND_FILTER:
    case SXML_IR_EXPRESSION_KIND_QUANTIFIED:
    case SXML_IR_EXPRESSION_KIND_SORT:
    case SXML_IR_EXPRESSION_KIND_TRY_CATCH:
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ATTRIBUTE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_NAMESPACE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_COMMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_SHALLOW_COPY:
    case SXML_IR_EXPRESSION_KIND_APPLY_TEMPLATES:
    case SXML_IR_EXPRESSION_KIND_STREAM:
    case SXML_IR_EXPRESSION_KIND_GLOBAL_READ:
    case SXML_IR_EXPRESSION_KIND_MERGE:
    case SXML_IR_EXPRESSION_KIND_COUNT:
        break;
    }
    return false;
}

/* The slot of the global a GLOBAL_READ in function names, or NULL when
   the function's unit has no global table (D154) or no such global. */
static sxml_evaluator_slot *sxml_global_read_slot(sxml_dynamic_context *context,
                                                  const sxml_ir_function *function,
                                                  const sxml_ir_global_read *read) {
    sxml_evaluator_global_table *table = sxml_evaluator_find_global_table(context, function->unit);
    if (table == NULL || read->global.value == 0 || read->global.value > table->slot_count) {
        return NULL;
    }
    return &table->slots[read->global.value - 1];
}

/* Resolves index past GLOBAL_READs whose globals are computed (or have
   nothing to compute) and returns the expression evaluated next. */
static const sxml_ir_expression *sxml_past_global_reads(sxml_dynamic_context *context,
                                                        const sxml_ir_function *function,
                                                        sxml_ir_expression_index *index) {
    for (;;) {
        const sxml_ir_expression *read = sxml_ir_unit_get_expression(function->unit, *index);
        if (read->expression_kind != SXML_IR_EXPRESSION_KIND_GLOBAL_READ) {
            return read;
        }
        const sxml_evaluator_slot *slot = sxml_global_read_slot(context, function, &read->global_read);
        if (slot != NULL && slot->slot_state != SXML_EVALUATOR_SLOT_STATE_BOUND) {
            return read;
        }
        *index = read->global_read.body;
    }
}

static sxml_status sxml_machine_push_at(sxml_dynamic_context *context,
                                       const sxml_evaluator_task *operand,
                                       sxml_ir_expression_index expression) {
    if (expression.value == operand->expression.value) {
        return sxml_machine_push(context, operand);
    }
    sxml_evaluator_task passed = *operand;
    passed.expression = expression;
    return sxml_machine_push(context, &passed);
}

/*
 * Pushes operand, an EXPRESSION task whose value the top task takes on its
 * next turn (a MAP's body, a predicate, a LET's bound expression, a
 * quantified condition, a sort key), or runs it in place (glossary
 * leaf_in_place): a leaf expression in the top task's own frame that
 * delivers nothing is computed now, without a task of its own, and its
 * value is left as the task value, as sxml_machine_finish leaves it. The
 * leaf is charged the step its task's turn would have been (D89), so step
 * counts do not change. When it fails, the task is pushed after all and
 * the failure returned, so the machine loop locates and catches the error
 * at the operand's task, as when the task fails in its turn; when the
 * step cannot be charged, the task is pushed and the loop's charge fails
 * the same way.
 */
static sxml_status sxml_machine_push_operand(sxml_dynamic_context *context,
                                             const sxml_evaluator_task *operand) {
    const sxml_evaluator_task *top = sxml_machine_top(context);
    if (operand->task_kind != SXML_EVALUATOR_TASK_KIND_EXPRESSION || operand->phase != 0 ||
        operand->delivers_content || operand->catches_errors || operand->counts_depth ||
        operand->function != top->function || operand->frame_base != top->frame_base) {
        return sxml_machine_push(context, operand);
    }
    /* Past the reads of computed globals (D234): the same leaves as
       without them. */
    sxml_ir_expression_index index = operand->expression;
    const sxml_ir_expression *expression =
        sxml_past_global_reads(context, operand->function, &index);
    sxml_sequence value = {0};
    sxml_status status;
    if (sxml_expression_kind_is_leaf(expression->expression_kind)) {
        if (sxml_dynamic_context_charge_steps(context, 1) != SXML_STATUS_OK) {
            return sxml_machine_push_at(context, operand, index);
        }
        status = sxml_make_leaf_value(context, expression, &value);
    } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL &&
               expression->deferred_input.value == 0 && expression->item_demand == 0 &&
               operand->item_demand == 0 && sxml_ir_call_is_frame_local(&expression->static_call)) {
        if (sxml_dynamic_context_charge_steps(context, 1) != SXML_STATUS_OK) {
            return sxml_machine_push_at(context, operand, index);
        }
        sxml_evaluator_task *parent = sxml_machine_top(context);
        const sxml_ir_expression_index previous = parent->expression;
        const uint64_t demand = parent->item_demand;
        parent->expression = index;
        parent->item_demand = 0;
        status = sxml_static_leaf_value(context, &expression->static_call, &value);
        parent = sxml_machine_top(context);
        parent->expression = previous;
        parent->item_demand = demand;
    } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_MAP &&
               expression->deferred_input.value == 0) {
        const sxml_ir_map *map = &expression->map;
        const sxml_ir_expression *body = sxml_ir_unit_get_expression(operand->function->unit, map->body);
        sxml_sequence origin;
        if (!sxml_ir_map_is_axis_step(map, body) ||
            !sxml_machine_peek_atom(context, map->input, &origin) ||
            origin.content.representation != SXML_ITEM_REPRESENTATION_NODE) {
            return sxml_machine_push_at(context, operand, index);
        }
        /* One MAP step and the two steps charged by the batched axis. */
        status = sxml_dynamic_context_charge_steps(context, 3);
        if (status == SXML_STATUS_OK) {
            status = sxml_axis_value(context, body, origin, &value);
        }
    } else {
        return sxml_machine_push_at(context, operand, index);
    }
    if (status != SXML_STATUS_OK) {
        const sxml_status push_status = sxml_machine_push_at(context, operand, index);
        return push_status != SXML_STATUS_OK ? push_status : status;
    }
    sxml_sequence_release(context->task_value);
    context->task_value = value;
    context->has_task_value = true;
    return SXML_STATUS_OK;
}

/* The predicate of a FILTER when it is computed in the FILTER's own task,
   without a task of its own: a comparison, arithmetic or other leaf over
   atoms (sxml_make_leaf_value) that no subtask computes and that has no
   effect but its value, and that reads the focus (one that does not is
   computed once). NULL otherwise. */
static const sxml_ir_expression *sxml_filter_inline_predicate(const sxml_evaluator_task *task,
                                                              const sxml_ir_filter *filter) {
    if (filter->focus.context_value.value == 0 && filter->focus.context_position.value == 0 &&
        filter->focus.context_size.value == 0) {
        return NULL;
    }
    /* A predicate behind a GLOBAL_READ (D234) is not inline: whether a
       predicate is must not change while the FILTER runs. */
    const sxml_ir_expression *predicate =
        sxml_ir_unit_get_expression(task->function->unit, filter->predicate);
    const sxml_ir_expression_kind kind = predicate->expression_kind;
    const bool is_leaf =
        kind == SXML_IR_EXPRESSION_KIND_BINARY || kind == SXML_IR_EXPRESSION_KIND_UNARY ||
        kind == SXML_IR_EXPRESSION_KIND_CAST || kind == SXML_IR_EXPRESSION_KIND_CASTABLE ||
        kind == SXML_IR_EXPRESSION_KIND_INSTANCE_OF;
    return is_leaf ? predicate : NULL;
}

/* One item of a FILTER whose predicate is computed inline: the focus moves
   to the next item, the predicate's value decides it (as
   sxml_predicate_selects does for a value a task returned), and the task
   stays on top for the next item, one step each (D89). */
static sxml_status sxml_filter_select_inline(sxml_dynamic_context *context,
                                             const sxml_ir_filter *filter,
                                             const sxml_ir_expression *predicate) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_loop_state *loop = &task->details.loop;
    sxml_iteration_step step;
    sxml_status status = sxml_sequence_iterator_next(&loop->iterator, context->error_record, &step);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!step.has_item) {
        return sxml_loop_finish(context);
    }
    loop->position += 1;
    loop->current_item = step.item;
    sxml_machine_bind_focus(context,
                            &(sxml_focus_binding){.frame_base = task->frame_base,
                                                  .focus = filter->focus,
                                                  .value = sxml_sequence_from_item(step.item),
                                                  .position = loop->position,
                                                  .size = loop->size});
    sxml_sequence value = sxml_sequence_empty();
    status = sxml_make_leaf_value(context, predicate, &value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_predicate_outcome outcome = {.selects = false};
    status = sxml_predicate_selects(
        context, (sxml_predicate_test){.value = value, .position = loop->position}, &outcome);
    sxml_sequence_release(value);
    if (status == SXML_STATUS_OK && outcome.selects) {
        sxml_item_retain(loop->current_item);
        status = sxml_loop_append(context, loop, sxml_sequence_from_item(loop->current_item));
    }
    if (status == SXML_STATUS_OK && sxml_loop_has_enough(loop)) {
        return sxml_loop_finish(context);
    }
    return status;
}

/* Bits of the task phase of a FILTER beyond bit 0 (sxml_loop_start). */
enum {
    /* The value now computed is of a predicate that reads no focus slot. */
    SXML_FILTER_PHASE_ONCE = 1U << 1U,
    /* The value now computed is the candidates of the filter index task
       (src/evaluator_index.c). */
    SXML_FILTER_PHASE_INDEXING = 1U << 2U,
};

/* The fewest input items a FILTER looks up in a filter index for (D224):
   below, testing every item costs less than the memo does. */
#define SXML_FILTER_INDEX_MINIMUM_ITEM_COUNT 16

/*
 * A FILTER whose predicate is ". instance of T" over its focus value only
 * (as $V[. instance of gnode()] of a pattern rooted at a variable, XSLT
 * 4.0, 6.3.2.2): every item is matched against T in one step of this task,
 * charged a step per item as the inline predicate would be. When every
 * item matches, the value is the input itself, so a FILTER over it keeps
 * one input for its filter index (D224).
 */
/* True when two sequences are one value: the same item or the same cell
   (a cell's items never change). */
static bool sxml_sequence_is_identical(sxml_sequence first, sxml_sequence second) {
    return first.content.representation == second.content.representation &&
           first.content.flags == second.content.flags &&
           first.content.namespace_number == second.content.namespace_number &&
           first.content.type_or_node_index == second.content.type_or_node_index &&
           first.content.payload.bits == second.content.payload.bits;
}

static sxml_status sxml_filter_by_type(sxml_dynamic_context *context,
                                       const sxml_ir_filter *filter,
                                       sxml_sequence_type sequence_type) {
    sxml_loop_state *loop = &sxml_machine_top(context)->details.loop;
    uint64_t item_count = 0;
    sxml_status status = sxml_sequence_count(loop->input, context->error_record, &item_count);
    /* The memo (D149) keeps the last input of 16 items or more whose every
       item matched: the same input again (the same value: sequences do not
       change) is the value without a scan, one step (D229). */
    const sxml_evaluation_memo_key memo_key = {.computation = filter,
                                               .computation_number = 1,
                                               .subject = sxml_atomic_item_from_integer(0)};
    const bool is_memoized = item_count >= SXML_FILTER_INDEX_MINIMUM_ITEM_COUNT;
    sxml_sequence matched_input = sxml_sequence_empty();
    if (status == SXML_STATUS_OK && is_memoized &&
        sxml_dynamic_context_find_memo(context, &memo_key, &matched_input) &&
        sxml_sequence_is_identical(matched_input, loop->input)) {
        status = sxml_dynamic_context_charge_steps(context, 1);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_sequence_retain(loop->input);
        return sxml_machine_finish(context, loop->input);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_dynamic_context_charge_steps(context, item_count);
    }
    /* First pass: whether every item matches. */
    bool is_every_item = true;
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(loop->input);
    while (status == SXML_STATUS_OK && is_every_item) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        sxml_type_match match = {.is_match = false};
        status = sxml_evaluator_match_sequence_type(
            context,
            &(sxml_type_match_request){.value = sxml_sequence_from_item(step.item),
                                       .sequence_type = sequence_type,
                                       .error_record = context->error_record},
            &match);
        is_every_item = match.is_match;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (is_every_item) {
        if (is_memoized) {
            status = sxml_dynamic_context_store_memo(
                context, &(sxml_evaluation_memo_entry){.key = memo_key, .value = loop->input});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        sxml_sequence_retain(loop->input);
        return sxml_machine_finish(context, loop->input);
    }
    iterator = sxml_sequence_iterator_start(loop->input);
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        sxml_type_match match = {.is_match = false};
        status = sxml_evaluator_match_sequence_type(
            context,
            &(sxml_type_match_request){.value = sxml_sequence_from_item(step.item),
                                       .sequence_type = sequence_type,
                                       .error_record = context->error_record},
            &match);
        if (status == SXML_STATUS_OK && match.is_match) {
            sxml_item_retain(step.item);
            status = sxml_loop_append(context, loop, sxml_sequence_from_item(step.item));
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_loop_finish(context);
}

/* Moves a FILTER's focus to the next item and evaluates the predicate,
   or finishes after the last item. */
static sxml_status sxml_filter_advance(sxml_dynamic_context *context,
                                       const sxml_ir_filter *filter) {
    sxml_loop_progress progress = {.is_done = false};
    sxml_status status = sxml_loop_advance_focus(
        context, (sxml_loop_advance){.focus = filter->focus, .body = filter->predicate},
        &progress);
    if (status == SXML_STATUS_OK && progress.is_done) {
        status = sxml_loop_finish(context);
    }
    return status;
}

static sxml_status sxml_filter_apply_prepared(sxml_dynamic_context *context) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_sequence predicate = task->prepared_predicate;
    if (sxml_is_predicate_range(predicate)) {
        sxml_position_interval positions;
        const sxml_status status = sxml_predicate_range_bounds(predicate, context->error_record,
                                                               &positions);
        return status == SXML_STATUS_OK ? sxml_filter_finish_positions(context, positions) : status;
    }
    const sxml_sequence_representation kind = sxml_sequence_get_representation(predicate);
    if (kind == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
        kind == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        sxml_constant_filter outcome = {.is_handled = false};
        const sxml_status status = sxml_filter_by_constant(context, predicate, &outcome);
        if (status != SXML_STATUS_OK || outcome.is_handled) {
            return status;
        }
    }
    sxml_loop_state *loop = &task->details.loop;
    for (;;) {
        sxml_iteration_step step;
        sxml_status status = sxml_sequence_iterator_next(&loop->iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!step.has_item || sxml_loop_has_enough(loop)) {
            return sxml_loop_finish(context);
        }
        status = sxml_dynamic_context_charge_steps(context, 1);
        sxml_predicate_outcome outcome = {.selects = false};
        if (status == SXML_STATUS_OK) {
            loop->position += 1;
            status = sxml_predicate_selects(context,
                (sxml_predicate_test){.value = predicate, .position = loop->position}, &outcome);
        }
        if (status == SXML_STATUS_OK && outcome.selects) {
            sxml_item_retain(step.item);
            status = sxml_loop_append(context, loop, sxml_sequence_from_item(step.item));
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
}

/* FILTER (XPath 4.0, section 4.4.1). A predicate whose focus slots are
   all unused (it does not depend on the focus) has the same value for
   every item, so it is computed once and applied as a constant one is:
   $sequence[$k] takes one item instead of testing every position. A leaf
   predicate is computed in this task (sxml_filter_inline_predicate). A
   FILTER with a filter index and a long input asks the filter index task
   for candidates first (src/evaluator_index.c, D224). */
static sxml_status sxml_machine_step_filter(sxml_dynamic_context *context,
                                            const sxml_ir_filter *filter) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_status status = SXML_STATUS_OK;
    const sxml_ir_expression *inline_predicate = sxml_filter_inline_predicate(task, filter);
    if ((task->phase & SXML_FILTER_PHASE_INDEXING) != 0) {
        /* The predicate is tested on the candidates only (D224): every
           other item has a key that does not compare with the probe, so
           the predicate is false for it. */
        task->phase &= ~(uint32_t)SXML_FILTER_PHASE_INDEXING;
        sxml_loop_state *loop = &task->details.loop;
        sxml_sequence_release(loop->input);
        loop->input = sxml_machine_take_value(context);
        loop->iterator = sxml_sequence_iterator_start(loop->input);
        if (inline_predicate != NULL) {
            return sxml_filter_select_inline(context, filter, inline_predicate);
        }
        return sxml_filter_advance(context, filter);
    }
    if (inline_predicate != NULL && task->phase == 1) {
        return sxml_filter_select_inline(context, filter, inline_predicate);
    }
    if ((task->phase & SXML_FILTER_PHASE_ONCE) != 0) {
        task->prepared_predicate = sxml_machine_take_value(context);
        return sxml_filter_apply_prepared(context);
    } else if (task->phase == 0) {
        const sxml_ir_expression *predicate =
            sxml_ir_unit_get_expression(task->function->unit, filter->predicate);
        const bool is_constant =
            predicate->expression_kind == SXML_IR_EXPRESSION_KIND_ATOM &&
            predicate->atom.atom_kind == SXML_IR_ATOM_KIND_CONSTANT;
        status = sxml_loop_start(
            context, (sxml_loop_input){.input = filter->input,
                                       .needs_size = filter->focus.context_size.value != 0});
        if (status == SXML_STATUS_OK) {
            status = sxml_loop_take_demand(context, NULL);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        task = sxml_machine_top(context);
        if (task->has_prepared_predicate) {
            return sxml_filter_apply_prepared(context);
        }
        sxml_position_filter position_filter = {.is_handled = false};
        status = sxml_filter_by_positions(context, filter, &position_filter);
        if (status != SXML_STATUS_OK || position_filter.is_handled) {
            return status;
        }
        uint64_t remaining;
        if (filter->evaluates_once_with_size && task->details.loop.size <= INT64_MAX &&
            sxml_dynamic_context_plan_budget(context, &remaining) &&
            context->maximum_evaluation_depth == SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH) {
            const uint64_t size = task->details.loop.size;
            if (size == 0) {
                return sxml_loop_finish(context);
            }
            sxml_machine_bind(context, (sxml_slot_binding){.frame_base = task->frame_base,
                .slot = filter->focus.context_size},
                sxml_sequence_from_item(sxml_atomic_item_from_integer((int64_t)size)));
            task->phase |= SXML_FILTER_PHASE_ONCE;
            const sxml_evaluator_task predicate_task =
                sxml_expression_task(task->function, task->frame_base, filter->predicate);
            return sxml_machine_push_operand(context, &predicate_task);
        }
        if (predicate->expression_kind == SXML_IR_EXPRESSION_KIND_INSTANCE_OF &&
            predicate->type_test.value.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
            predicate->type_test.value.slot.value == filter->focus.context_value.value &&
            filter->focus.context_position.value == 0 && filter->focus.context_size.value == 0) {
            return sxml_filter_by_type(context, filter, predicate->type_test.sequence_type);
        }
        const bool prefers_index = filter->index.key.value != 0 &&
                                   !sxml_is_integer_range(task->details.loop.input);
        if (!prefers_index && (predicate->expression_kind == SXML_IR_EXPRESSION_KIND_LET ||
                               predicate->expression_kind == SXML_IR_EXPRESSION_KIND_BINARY)) {
            bool handled;
            status = sxml_try_scalar_loop(context,
                &(sxml_scalar_loop_request){.operation = SXML_SCALAR_LOOP_FILTER,
                    .input = task->details.loop.input, .focus = filter->focus, .body = filter->predicate},
                &handled);
            if (status != SXML_STATUS_OK || handled) {
                return status;
            }
        }
        if (filter->index.key.value != 0) {
            uint64_t item_count = 0;
            status = sxml_sequence_count(task->details.loop.input, context->error_record,
                                         &item_count);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (item_count >= SXML_FILTER_INDEX_MINIMUM_ITEM_COUNT) {
                task->phase |= SXML_FILTER_PHASE_INDEXING;
                return sxml_evaluator_start_filter_index(
                    context, &(sxml_filter_index_request){.filter = filter,
                                                          .input = task->details.loop.input});
            }
        }
        if (is_constant) {
            sxml_constant_filter constant_filter = {.is_handled = false};
            status = sxml_filter_by_constant(
                context,
                sxml_ir_unit_get_constant(task->function->unit, predicate->atom.constant),
                &constant_filter);
            if (status != SXML_STATUS_OK || constant_filter.is_handled) {
                return status;
            }
        } else if (filter->focus.context_value.value == 0 &&
                   filter->focus.context_position.value == 0 &&
                   filter->focus.context_size.value == 0) {
            if (sxml_sequence_get_representation(task->details.loop.input) ==
                SXML_SEQUENCE_REPRESENTATION_EMPTY) {
                return sxml_loop_finish(context);
            }
            task->phase |= SXML_FILTER_PHASE_ONCE;
            const sxml_evaluator_task predicate_task =
                sxml_expression_task(task->function, task->frame_base, filter->predicate);
            return sxml_machine_push_operand(context, &predicate_task);
        } else if (inline_predicate != NULL) {
            return sxml_filter_select_inline(context, filter, inline_predicate);
        }
    } else {
        const sxml_sequence value = sxml_machine_take_value(context);
        sxml_predicate_outcome outcome = {.selects = false};
        status = sxml_predicate_selects(
            context,
            (sxml_predicate_test){.value = value, .position = task->details.loop.position},
            &outcome);
        sxml_sequence_release(value);
        if (status == SXML_STATUS_OK && outcome.selects) {
            sxml_item_retain(task->details.loop.current_item);
            status = sxml_loop_append(context, &task->details.loop,
                                      sxml_sequence_from_item(task->details.loop.current_item));
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (sxml_loop_has_enough(&task->details.loop)) {
            return sxml_loop_finish(context);
        }
    }
    return sxml_filter_advance(context, filter);
}

/* QUANTIFIED (XPath 4.0, section 4.15): stops at the first item that
   decides. */
static sxml_status sxml_machine_step_quantified(sxml_dynamic_context *context,
                                                const sxml_ir_quantified *quantified) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const bool is_some = quantified->quantifier == SXML_IR_QUANTIFIER_SOME;
    sxml_status status = SXML_STATUS_OK;
    if (task->phase == 0) {
        status = sxml_loop_start(
            context, (sxml_loop_input){.input = quantified->input, .needs_size = false});
        if (status == SXML_STATUS_OK) {
            task = sxml_machine_top(context);
            bool handled;
            status = sxml_try_scalar_loop(context,
                &(sxml_scalar_loop_request){
                    .operation = is_some ? SXML_SCALAR_LOOP_SOME : SXML_SCALAR_LOOP_EVERY,
                    .input = task->details.loop.input, .focus = {.context_value = quantified->variable},
                    .body = quantified->condition},
                &handled);
            if (status != SXML_STATUS_OK || handled) {
                return status;
            }
        }
    } else {
        const sxml_sequence value = sxml_machine_take_value(context);
        sxml_effective_boolean_value effective_boolean_value = {.is_true = false};
        status = sxml_evaluator_compute_effective_boolean_value(
            value, context->error_record, &effective_boolean_value);
        sxml_sequence_release(value);
        if (status == SXML_STATUS_OK && effective_boolean_value.is_true == is_some) {
            return sxml_machine_finish(
                context, sxml_sequence_from_item(is_some ? sxml_atomic_item_true()
                                                         : sxml_atomic_item_false()));
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    task = sxml_machine_top(context);
    sxml_loop_state *loop = &task->details.loop;
    sxml_iteration_step step;
    status = sxml_sequence_iterator_next(&loop->iterator, context->error_record, &step);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!step.has_item) {
        return sxml_machine_finish(
            context, sxml_sequence_from_item(is_some ? sxml_atomic_item_false()
                                                     : sxml_atomic_item_true()));
    }
    sxml_item_retain(step.item);
    sxml_machine_bind(context,
                      (sxml_slot_binding){.frame_base = task->frame_base,
                                          .slot = quantified->variable},
                      sxml_sequence_from_item(step.item));
    const sxml_evaluator_task condition =
        sxml_expression_task(task->function, task->frame_base, quantified->condition);
    return sxml_machine_push_operand(context, &condition);
}

/* How one sort key compares, resolved once per SORT. */
typedef struct sxml_sort_key_rule {
    sxml_collation collation;
    bool is_descending;
    bool empty_is_least;
} sxml_sort_key_rule;

/* What the sort comparison needs. */
typedef struct sxml_sort_comparison {
    sxml_dynamic_context *context;
    const sxml_sort_state *sort_state;
    const sxml_sort_key_rule *key_rules;
    int16_t implicit_timezone_offset_minutes;
} sxml_sort_comparison;

/* The values of one sort key for two items. */
typedef struct sxml_sort_key_values {
    sxml_sequence first;
    sxml_sequence second;
    const sxml_sort_key_rule *rule;
} sxml_sort_key_values;

/* Orders two values of one sort key in ascending order: the empty
   sequence least or greatest, then item by item as fn:compare does under
   the key's collation, a shorter sequence before a longer one it starts
   (XQuery 4.0, 4.13.9: NaN below every other number; XSLT 4.0, 13.1.2:
   composite sort keys). */
static sxml_status sxml_compare_sort_key_values(const sxml_sort_comparison *comparison,
                                                sxml_sort_key_values values,
                                                sxml_ordering *ordering) {
    sxml_dynamic_context *context = comparison->context;
    sxml_sequence_iterator first_iterator = sxml_sequence_iterator_start(values.first);
    sxml_sequence_iterator second_iterator = sxml_sequence_iterator_start(values.second);
    for (bool is_first_item = true;; is_first_item = false) {
        sxml_iteration_step first_step;
        sxml_iteration_step second_step;
        sxml_status status =
            sxml_sequence_iterator_next(&first_iterator, context->error_record, &first_step);
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_iterator_next(&second_iterator, context->error_record,
                                                 &second_step);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!first_step.has_item || !second_step.has_item) {
            if (first_step.has_item == second_step.has_item) {
                *ordering = SXML_ORDERING_EQUAL;
            } else {
                /* An empty key is least or greatest; a sequence that ends
                   first is less. */
                const bool first_is_less =
                    is_first_item ? (!first_step.has_item) == values.rule->empty_is_least
                                  : !first_step.has_item;
                *ordering = first_is_less ? SXML_ORDERING_LESS : SXML_ORDERING_GREATER;
            }
            return SXML_STATUS_OK;
        }
        status = sxml_function_library_compare_collated(
            context->item_heap,
            &(sxml_collated_comparison){
                .collation = &values.rule->collation,
                .comparison = {.first = first_step.item,
                               .second = second_step.item,
                               .implicit_timezone_offset_minutes =
                                   comparison->implicit_timezone_offset_minutes,
                               .error_record = context->error_record,
                               .name_pool = sxml_item_heap_get_name_pool(context->item_heap)}},
            ordering);
        if (status != SXML_STATUS_OK || *ordering != SXML_ORDERING_EQUAL) {
            return status;
        }
    }
}

/* Orders two items by their keys, major to minor; a descending key
   reverses its whole order, empty keys included (XQuery 4.0, 4.13.9). */
static sxml_status sxml_compare_sort_keys(void *state, sxml_index_pair pair,
                                          sxml_ordering *ordering) {
    const sxml_sort_comparison *comparison = state;
    const sxml_sort_state *sort_state = comparison->sort_state;
    const size_t key_count = sort_state->key_count;
    *ordering = SXML_ORDERING_EQUAL;
    for (size_t key_index = 0; key_index < key_count; key_index += 1) {
        const sxml_sort_key_rule *rule = &comparison->key_rules[key_index];
        sxml_ordering key_ordering = SXML_ORDERING_EQUAL;
        const sxml_status status = sxml_compare_sort_key_values(
            comparison,
            (sxml_sort_key_values){
                .first = sort_state->key_values[pair.first_index * key_count + key_index],
                .second = sort_state->key_values[pair.second_index * key_count + key_index],
                .rule = rule},
            &key_ordering);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (key_ordering != SXML_ORDERING_EQUAL) {
            if (rule->is_descending) {
                key_ordering = key_ordering == SXML_ORDERING_LESS ? SXML_ORDERING_GREATER
                                                                  : SXML_ORDERING_LESS;
            }
            *ordering = key_ordering;
            return SXML_STATUS_OK;
        }
    }
    return SXML_STATUS_OK;
}

/* The string an optional xs:string atom of a sort key gives; false for
   NONE. */
typedef struct sxml_sort_key_text {
    bool is_present;
    sxml_byte_view utf8;
} sxml_sort_key_text;

static sxml_status sxml_read_sort_key_text(sxml_dynamic_context *context, sxml_ir_atom atom,
                                           sxml_sort_key_text *text) {
    *text = (sxml_sort_key_text){.is_present = false, .utf8 = {.bytes = NULL, .byte_count = 0}};
    if (atom.atom_kind == SXML_IR_ATOM_KIND_NONE) {
        return SXML_STATUS_OK;
    }
    sxml_sequence value = sxml_sequence_empty();
    sxml_status status = sxml_machine_read_atom(context, atom, &value);
    if (status != SXML_STATUS_OK ||
        sxml_sequence_get_representation(value) == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        return status;
    }
    sxml_atomic_datum datum;
    status = sxml_atomic_item_get_datum(value.content, &datum);
    if (status == SXML_STATUS_OK && datum.datum_kind != SXML_DATUM_KIND_STRING) {
        status = SXML_STATUS_INVALID_ARGUMENT;
    }
    if (status == SXML_STATUS_OK) {
        /* The string stays with the atom's value, which the frame or the
           unit holds while the SORT runs. */
        *text = (sxml_sort_key_text){.is_present = true,
                                     .utf8 = datum.datum_details.string.utf8};
    }
    return status;
}

/* Resolves each key's collation (D116: F&O 4.0, 5.2.7, through the one
   resolver; FOCH0002 for a URI sxml does not support) and direction. */
static sxml_status sxml_resolve_sort_key_rules(sxml_dynamic_context *context,
                                               sxml_ir_sort_key_view sort_keys,
                                               sxml_sort_key_rule *key_rules) {
    const sxml_function_call call = {.dynamic_context = context,
                                     .item_heap = context->item_heap,
                                     .error_record = context->error_record};
    sxml_status status = SXML_STATUS_OK;
    for (size_t key_index = 0; status == SXML_STATUS_OK && key_index < sort_keys.sort_key_count;
         key_index += 1) {
        const sxml_ir_sort_key *sort_key = &sort_keys.sort_keys[key_index];
        sxml_sort_key_rule *rule = &key_rules[key_index];
        *rule = (sxml_sort_key_rule){
            .collation = sxml_collation_codepoint(),
            .is_descending = sort_key->direction == SXML_IR_SORT_DIRECTION_DESCENDING,
            .empty_is_least = sort_key->empty_order == SXML_IR_EMPTY_ORDER_LEAST};
        sxml_sort_key_text text;
        status = sxml_read_sort_key_text(context, sort_key->collation, &text);
        if (status == SXML_STATUS_OK) {
            /* Without a collation, the default collation (XQuery 4.0,
               "Order By Clause"; XSLT 4.0, "The Default Collation"). */
            status = sxml_function_library_find_collation(
                &call,
                text.is_present ? text.utf8 : (sxml_byte_view){.bytes = NULL, .byte_count = 0},
                &rule->collation);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_read_sort_key_text(context, sort_key->order, &text);
        }
        if (status == SXML_STATUS_OK && text.is_present) {
            rule->is_descending =
                sxml_byte_view_equals(text.utf8, SXML_BYTE_VIEW_FROM_LITERAL("descending"));
        }
    }
    return status;
}

static sxml_status sxml_sorted_value(sxml_dynamic_context *context, const sxml_loop_state *loop,
                                     const size_t *indices, sxml_sequence *value) {
    const sxml_sort_state *state = loop->sort_state;
    sxml_stored_node_span nodes;
    const bool stores_nodes = sxml_sequence_read_stored_node_span(loop->input, &nodes);
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate_array(context->allocator,
        (sxml_array_allocation_request){.element_count = state->item_count,
            .element_size = stores_nodes ? sizeof(uint32_t) : sizeof(sxml_item),
            .element_alignment = stores_nodes ? alignof(uint32_t) : alignof(sxml_item)}, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (stores_nodes) {
        uint32_t *numbers = memory;
        nodes.is_document_ordered = true;
        for (size_t position = 0; position < state->item_count; ++position) {
            numbers[position] = nodes.numbers[indices[position]];
            nodes.is_document_ordered &= position == 0 || numbers[position - 1] < numbers[position];
        }
        nodes.numbers = numbers;
        status = sxml_sequence_make_stored_node_vector(context->item_heap, nodes, value);
    } else {
        sxml_item *items = memory;
        for (size_t position = 0; position < state->item_count; ++position) {
            items[position] = state->items[indices[position]];
        }
        status = sxml_sequence_make_vector(context->item_heap,
            (sxml_item_view){.items = items, .item_count = state->item_count}, value);
    }
    sxml_allocator_release(context->allocator, memory);
    return status;
}

/* Sorts the items of the SORT on top by their computed keys and finishes
   with them. */
static sxml_status sxml_sort_finish(sxml_dynamic_context *context,
                                    const sxml_ir_sort *sort) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_sort_state *sort_state = task->details.loop.sort_state;
    const size_t item_count = sort_state->item_count;
    const sxml_ir_sort_key_view sort_keys =
        sxml_ir_unit_get_sort_keys(task->function->unit, sort->keys);
    if (sort_keys.sort_key_count == 0) {
        return sxml_machine_finish(context, sxml_sequence_empty());
    }
    /* The key rules, then the positions (at least one). */
    size_t rules_byte_count = 0;
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(sort_keys.sort_key_count,
                                            sizeof(sxml_sort_key_rule), &rules_byte_count);
    if (status == SXML_STATUS_OK) {
        status = sxml_size_multiply(item_count == 0 ? 1 : item_count, sizeof(size_t),
                                    &byte_count);
    }
    void *rules_memory = NULL;
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = rules_byte_count,
                                      .alignment = alignof(sxml_sort_key_rule)},
            &rules_memory);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = byte_count, .alignment = alignof(size_t)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        if (rules_memory != NULL) {
            sxml_allocator_release(context->allocator, rules_memory);
        }
        return status;
    }
    sxml_sort_key_rule *key_rules = rules_memory;
    size_t *indices = memory;
    for (size_t item_index = 0; item_index < item_count; item_index += 1) {
        indices[item_index] = item_index;
    }
    /* The collations are checked even for an empty input (XSLT 4.0,
       13.1.3 permits it). */
    status = sxml_resolve_sort_key_rules(context, sort_keys, key_rules);
    if (status == SXML_STATUS_OK && item_count == 0) {
        sxml_allocator_release(context->allocator, memory);
        sxml_allocator_release(context->allocator, rules_memory);
        return sxml_machine_finish(context, sxml_sequence_empty());
    }
    int16_t timezone = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_dynamic_context_read_implicit_timezone(context, &timezone);
    }
    sxml_sort_comparison comparison = {.context = context,
                                       .sort_state = sort_state,
                                       .key_rules = key_rules,
                                       .implicit_timezone_offset_minutes = timezone};
    bool did_sort = false;
    if (status == SXML_STATUS_OK && sort_keys.sort_key_count <= 64) {
        uint64_t descending = 0;
        for (size_t key = 0; key < sort_keys.sort_key_count; ++key) {
            if (key_rules[key].is_descending) {
                descending |= UINT64_C(1) << key;
            }
        }
        status = sxml_evaluator_sort_numeric_keys(context,
            &(sxml_numeric_key_sort_request){.indices = indices, .keys = sort_state->key_values,
                .item_count = item_count, .key_count = sort_keys.sort_key_count,
                .descending_columns = descending}, &did_sort);
    }
    if (status == SXML_STATUS_OK && !did_sort) {
        status = sxml_evaluator_sort_indices(
            context->allocator,
            &(sxml_index_sort_request){.indices = indices,
                                       .index_count = item_count,
                                       .compare = sxml_compare_sort_keys,
                                       .compare_state = &comparison});
    }
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_sorted_value(context, &task->details.loop, indices, &value);
    }
    sxml_allocator_release(context->allocator, memory);
    sxml_allocator_release(context->allocator, rules_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_machine_finish(context, value);
}

/* Allocates the sort state of the SORT on top over its input's items. */
static sxml_status sxml_sort_start(sxml_dynamic_context *context, size_t key_count) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_loop_state *loop = &task->details.loop;
    uint64_t item_count = 0;
    sxml_status status = sxml_sequence_count(loop->input, context->error_record, &item_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t value_count = 0;
    size_t values_offset = 0;
    size_t byte_count = 0;
    if (item_count > SIZE_MAX) {
        return SXML_STATUS_ARITHMETIC_OVERFLOW;
    }
    status = sxml_size_multiply((size_t)item_count, key_count, &value_count);
    if (status == SXML_STATUS_OK) {
        status = sxml_size_multiply((size_t)item_count, sizeof(sxml_item), &values_offset);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_size_add(values_offset, sizeof(sxml_sort_state), &values_offset);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_size_multiply(value_count, sizeof(sxml_sequence), &byte_count);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_size_add(byte_count, values_offset, &byte_count);
    }
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = alignof(sxml_sort_state)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_sort_state *sort_state = memory;
    void *items_place = (uint8_t *)memory + sizeof(sxml_sort_state);
    void *values_place = (uint8_t *)memory + values_offset;
    sort_state->items = items_place;
    sort_state->item_count = (size_t)item_count;
    sort_state->key_count = key_count;
    sort_state->key_values = values_place;
    sort_state->next_value_index = 0;
    sort_state->prepared_key_mask = 0;
    loop->sort_state = sort_state;
    loop->size = item_count;
    for (size_t item_index = 0; status == SXML_STATUS_OK && item_index < item_count;
         item_index += 1) {
        status = sxml_sequence_get_item(
            loop->input,
            (sxml_item_request){.item_index = item_index,
                                .error_record = context->error_record},
            &sort_state->items[item_index]);
    }
    return status;
}

static sxml_status sxml_sort_prepare_integer_keys(sxml_dynamic_context *context,
                                                  const sxml_ir_sort *sort) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_sort_state *state = task->details.loop.sort_state;
    if (state->item_count < 128 || state->key_count == 0 || state->key_count > 64) {
        return SXML_STATUS_OK;
    }
    const sxml_ir_sort_key_view keys = sxml_ir_unit_get_sort_keys(task->function->unit, sort->keys);
    if (keys.sort_key_count != state->key_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    for (size_t key = 0; key < keys.sort_key_count; ++key) {
        const sxml_scalar_loop_request loop = {.operation = SXML_SCALAR_LOOP_MAP,
            .input = task->details.loop.input, .focus = sort->focus, .body = keys.sort_keys[key].key};
        sxml_sequence column = sxml_sequence_empty();
        bool prepared;
        sxml_status status = sxml_evaluate_scalar_loop(
            context, task->function, &loop, sxml_machine_peek_atom, &column, &prepared);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!prepared) {
            continue;
        }
        sxml_sequence_iterator iterator = sxml_sequence_iterator_start(column);
        for (size_t row = 0; row < state->item_count; ++row) {
            sxml_iteration_step step;
            status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
            if (status != SXML_STATUS_OK) {
                break;
            }
            if (!step.has_item) {
                status = SXML_STATUS_INVALID_ARGUMENT;
                break;
            }
            state->key_values[row * state->key_count + key] = sxml_sequence_from_item(step.item);
        }
        sxml_sequence_release(column);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        state->prepared_key_mask |= UINT64_C(1) << key;
    }
    const uint64_t all_keys = UINT64_MAX >> (64 - state->key_count);
    if (state->prepared_key_mask == all_keys) {
        state->next_value_index = state->item_count * state->key_count;
    }
    return SXML_STATUS_OK;
}

/* SORT: computes every key of every item with the item as focus, then
   sorts stably (XQuery 4.0 "order by", xsl:sort). */
static sxml_status sxml_machine_step_sort(sxml_dynamic_context *context,
                                          const sxml_ir_sort *sort) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const size_t key_count = sort->keys.sort_key_count;
    sxml_status status = SXML_STATUS_OK;
    if (task->phase == 0) {
        status = sxml_loop_start(
            context, (sxml_loop_input){.input = sort->input, .needs_size = false});
        if (status == SXML_STATUS_OK) {
            status = sxml_sort_start(context, key_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_sort_prepare_integer_keys(context, sort);
        }
    } else {
        const sxml_sequence value = sxml_machine_take_value(context);
        sxml_sequence atomized = sxml_sequence_empty();
        status = sxml_machine_atomize(context, value, &atomized);
        sxml_sequence_release(value);
        if (status == SXML_STATUS_OK) {
            uint64_t item_count = 0;
            status = sxml_sequence_count(atomized, context->error_record, &item_count);
            const size_t key_index = task->details.loop.sort_state->next_value_index %
                                     key_count;
            const sxml_ir_sort_key_view sort_keys =
                sxml_ir_unit_get_sort_keys(task->function->unit, sort->keys);
            if (status == SXML_STATUS_OK && item_count > 1 &&
                (key_index >= sort_keys.sort_key_count ||
                 !sort_keys.sort_keys[key_index].is_composite)) {
                status = sxml_error_record_report(context->error_record,
                                                  &sxml_sort_key_error);
            }
            if (status != SXML_STATUS_OK) {
                sxml_sequence_release(atomized);
            }
        }
        if (status == SXML_STATUS_OK) {
            sxml_sort_state *sort_state = task->details.loop.sort_state;
            sort_state->key_values[sort_state->next_value_index] = atomized;
            sort_state->next_value_index += 1;
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    task = sxml_machine_top(context);
    sxml_sort_state *sort_state = task->details.loop.sort_state;
    const size_t value_count = sort_state->item_count * key_count;
    if (sort_state->prepared_key_mask != 0) {
        while (sort_state->next_value_index < value_count &&
               (sort_state->prepared_key_mask & (UINT64_C(1) << (sort_state->next_value_index % key_count))) != 0) {
            sort_state->next_value_index += 1;
        }
    }
    if (sort_state->next_value_index == value_count) {
        return sxml_sort_finish(context, sort);
    }
    const size_t item_index = sort_state->next_value_index / key_count;
    const size_t key_index = sort_state->next_value_index % key_count;
    const sxml_ir_sort_key_view sort_keys =
        sxml_ir_unit_get_sort_keys(task->function->unit, sort->keys);
    if (sort_keys.sort_keys == NULL || key_index >= sort_keys.sort_key_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_machine_bind_focus(
        context, &(sxml_focus_binding){.frame_base = task->frame_base,
                                       .focus = sort->focus,
                                       .value = sxml_sequence_from_item(
                                           sort_state->items[item_index]),
                                       .position = item_index + 1,
                                       .size = sort_state->item_count});
    task->phase = 1;
    const sxml_evaluator_task key = sxml_expression_task(
        task->function, task->frame_base, sort_keys.sort_keys[key_index].key);
    return sxml_machine_push_operand(context, &key);
}

/* ------------------------------------------------------- Expressions */

/* Borrowed values of a list of atoms; a few on the C stack, more in
   allocator memory. */
#define SXML_EVALUATOR_INLINE_ATOM_COUNT 8U

typedef struct sxml_atom_values {
    sxml_sequence inline_values[SXML_EVALUATOR_INLINE_ATOM_COUNT];
    sxml_sequence *values;
    size_t value_count;
    bool is_allocated;
} sxml_atom_values;

static sxml_status sxml_atom_values_read(sxml_dynamic_context *context,
    sxml_ir_atom_list list,
                                         sxml_atom_values *values) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_ir_atom_view atoms = sxml_ir_unit_get_atoms(task->function->unit, list);
    values->values = values->inline_values;
    values->value_count = 0;
    values->is_allocated = false;
    if (atoms.atom_count > SXML_EVALUATOR_INLINE_ATOM_COUNT) {
        void *memory = NULL;
        sxml_status status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count =
                                          atoms.atom_count * sizeof(sxml_sequence),
                                      .alignment = alignof(sxml_sequence)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        values->values = memory;
        values->is_allocated = true;
    }
    for (size_t atom_index = 0; atom_index < atoms.atom_count; atom_index += 1) {
        sxml_status status = sxml_machine_read_atom(context, atoms.atoms[atom_index],
                                                    &values->values[atom_index]);
        if (status != SXML_STATUS_OK) {
            if (values->is_allocated) {
                sxml_allocator_release(context->allocator, values->values);
            }
            values->is_allocated = false;
            return status;
        }
    }
    values->value_count = atoms.atom_count;
    return SXML_STATUS_OK;
}

static void sxml_atom_values_finalize(sxml_dynamic_context *context,
                                      sxml_atom_values *values) {
    if (values->is_allocated) {
        sxml_allocator_release(context->allocator, values->values);
    }
    values->is_allocated = false;
}

/* Makes the task on top a CALL (it was an EXPRESSION; its loop fields are
   unused). Takes over function_item and arguments. */
static void sxml_machine_become_call(sxml_dynamic_context *context,
                                     const sxml_call_state *call) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    task->task_kind = SXML_EVALUATOR_TASK_KIND_CALL;
    task->phase = 0;
    task->details.call = *call;
}

/* The arguments of a static call of a leaf row: without the caller's focus
   (glossary `caller_focus`) when its context value is absent at run time,
   so the row sees no focus instead of the call raising XPDY0002. */
static sxml_status sxml_leaf_call_arguments(sxml_dynamic_context *context,
                                            const sxml_ir_static_call *static_call,
                                            sxml_ir_atom_list *arguments) {
    *arguments = static_call->arguments;
    const sxml_native_function *row = static_call->target.native_function;
    const size_t written_count = row->parameters.function_parameter_count;
    if ((row->properties & SXML_NATIVE_FUNCTION_TAKES_CALLER_FOCUS) == 0 ||
        arguments->atom_count != written_count + 3U) {
        return SXML_STATUS_OK;
    }
    const sxml_ir_atom_view atoms =
        sxml_ir_unit_get_atoms(sxml_machine_top(context)->function->unit, *arguments);
    const sxml_evaluator_slot *slot = NULL;
    const sxml_status status = sxml_machine_find_slot(context, atoms.atoms[written_count], &slot);
    if (status == SXML_STATUS_OK && slot != NULL &&
        slot->slot_state == SXML_EVALUATOR_SLOT_STATE_ABSENT) {
        arguments->atom_count = (uint32_t)written_count;
    }
    return status;
}

static inline sxml_status sxml_static_leaf_value(sxml_dynamic_context *context,
                                                 const sxml_ir_static_call *static_call,
                                                 sxml_sequence *result) {
    sxml_ir_atom_list arguments = {0};
    sxml_atom_values values;
    sxml_status status = sxml_leaf_call_arguments(context, static_call, &arguments);
    if (status == SXML_STATUS_OK) {
        status = sxml_atom_values_read(context, arguments, &values);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_function_call call = {
        .arguments = {.sequences = values.values, .sequence_count = values.value_count},
        .dynamic_context = context,
        .item_heap = context->item_heap,
        .error_record = context->error_record};
    status = static_call->target.native_function->call(&call, result);
    sxml_atom_values_finalize(context, &values);
    return status;
}

/* STATIC_CALL (XPath 4.0, section 4.5.1): arguments coerced by lowering. */
static bool sxml_machine_charge_inline_step(sxml_dynamic_context *context);

/* Bound static calls transfer their arguments straight into the callee
   frame. The pending CALL form preserves the machine's limit handling
   if it cannot take the call's turn here. */
static sxml_status sxml_start_static_ir_call(sxml_dynamic_context *context,
                                             const sxml_ir_static_call *static_call) {
    const sxml_ir_unit *unit = sxml_machine_top(context)->function->unit;
    sxml_sequence inline_arguments[SXML_INLINE_IR_ARGUMENT_COUNT];
    const size_t count = static_call->arguments.atom_count;
    sxml_ir_call call = {
        .callee = sxml_ir_unit_get_function(unit, static_call->target.function),
        .argument_count = count,
        .arguments_are_inline = count <= SXML_INLINE_IR_ARGUMENT_COUNT,
    };
    if (call.arguments_are_inline) {
        const sxml_ir_atom_view atoms = sxml_ir_unit_get_atoms(unit, static_call->arguments);
        call.arguments = inline_arguments;
        call.argument_count = 0;
        for (size_t index = 0; index < atoms.atom_count; ++index) {
            const sxml_status status = sxml_machine_copy_atom(context, atoms.atoms[index],
                                                              &inline_arguments[index]);
            if (status != SXML_STATUS_OK) {
                sxml_release_ir_call(context, &call);
                return status;
            }
            call.argument_count += 1;
        }
    } else {
        const sxml_status status = sxml_machine_copy_atoms(context, static_call->arguments, &call.arguments);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (sxml_machine_charge_inline_step(context)) {
        return sxml_machine_enter_ir_function(context, &call);
    }
    sxml_call_state pending = {.callee = call.callee, .argument_count = count,
                               .arguments_are_inline = call.arguments_are_inline};
    if (call.arguments_are_inline) {
        memcpy(pending.inline_arguments, inline_arguments, count * sizeof(*inline_arguments));
    } else {
        pending.arguments = call.arguments;
    }
    sxml_machine_become_call(context, &pending);
    return SXML_STATUS_OK;
}

static sxml_status sxml_start_static_call(sxml_dynamic_context *context,
                                          const sxml_ir_static_call *static_call) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    task->item_demand = sxml_expression_item_demand(task);
    const sxml_ir_function_target target = static_call->target;
    sxml_status status = SXML_STATUS_OK;
    switch (target.target_kind) {
    case SXML_IR_FUNCTION_TARGET_KIND_NATIVE: {
        const sxml_native_function *row = target.native_function;
        if (row->call != NULL) {
            sxml_sequence result = sxml_sequence_empty();
            status = sxml_static_leaf_value(context, static_call, &result);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            return sxml_machine_finish(context, result);
        }
        if (row->resumable_body == NULL) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        sxml_sequence *arguments = NULL;
        status = sxml_machine_copy_atoms(context, static_call->arguments, &arguments);
        if (status == SXML_STATUS_OK) {
            sxml_machine_become_call(
                context, &(sxml_call_state){.function_item = {.representation = 0},
                                            .callee = NULL,
                                            .native_function = row,
                                            .arguments = arguments,
                                            .argument_count =
                                                static_call->arguments.atom_count,
                                            .native_call = NULL});
        }
        return status;
    }
    case SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION:
        return sxml_start_static_ir_call(context, static_call);
    case SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR: {
        sxml_atom_values values;
        status = sxml_atom_values_read(context, static_call->arguments, &values);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_sequence atomized = sxml_sequence_empty();
        sxml_sequence result = sxml_sequence_empty();
        if (values.value_count == 1) {
            const sxml_status numeric_status = sxml_cast_untyped_numeric_node(context,
                (sxml_untyped_numeric_cast){.target = target.constructor_type, .value = values.values[0]}, &result);
            if (numeric_status != SXML_STATUS_INVALID_ARGUMENT) {
                sxml_atom_values_finalize(context, &values);
                return numeric_status == SXML_STATUS_OK ? sxml_machine_finish(context, result) : numeric_status;
            }
            status = sxml_machine_atomize(context, values.values[0], &atomized);
        } else {
            status = SXML_STATUS_INVALID_ARGUMENT;
        }
        sxml_atom_values_finalize(context, &values);
        if (status == SXML_STATUS_OK) {
            status = sxml_cast_make_value(
                context->item_heap,
                &(sxml_cast_request){.value = atomized,
                                     .target_type = target.constructor_type,
                                     .allows_empty = true,
                                     .namespace_bindings =
                                         sxml_dynamic_context_get_static_namespaces(context),
                                     .error_record = context->error_record},
                &result);
            sxml_sequence_release(atomized);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_machine_finish(context, result);
    }
    case SXML_IR_FUNCTION_TARGET_KIND_NONE:
        break;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

/*
 * The target of a dynamic call coerced to function(*)* (XPath 4.0, section
 * 4.6.3.1): function items (maps and arrays among them) stay, a JNode
 * gives the items of its jvalue (section 3.4.2), anything else is
 * XPTY0004. Writes the functions, owned, to *functions.
 */
static sxml_status sxml_coerce_call_target(sxml_dynamic_context *context,
                                           sxml_sequence value,
                                           sxml_sequence *functions) {
    sxml_sequence_builder *builder = NULL;
    sxml_status status = SXML_STATUS_OK;
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(value);
    uint64_t item_index = 0;
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&iterator, context->error_record, &step);
        if (status != SXML_STATUS_OK || !step.has_item) {
            break;
        }
        sxml_sequence items = sxml_sequence_from_item(step.item);
        if (sxml_item_get_kind(step.item) == SXML_ITEM_KIND_JSON_NODE) {
            sxml_json_node_description description;
            status = sxml_json_node_describe(step.item, &description);
            items = description.json_value;
        }
        sxml_sequence_iterator inner = sxml_sequence_iterator_start(items);
        while (status == SXML_STATUS_OK) {
            sxml_iteration_step inner_step;
            status = sxml_sequence_iterator_next(&inner, context->error_record,
                                                 &inner_step);
            if (status != SXML_STATUS_OK || !inner_step.has_item) {
                break;
            }
            if (!sxml_item_is_function_item(inner_step.item)) {
                status = sxml_error_record_report(context->error_record,
                                                  &sxml_single_function_error);
            }
        }
        if (status == SXML_STATUS_OK && builder == NULL &&
            sxml_item_get_kind(step.item) == SXML_ITEM_KIND_JSON_NODE) {
            /* The first JNode: copy the function items before it. */
            status = sxml_sequence_builder_create(
                context->allocator,
                &(sxml_sequence_builder_configuration){.item_heap = context->item_heap},
                &builder);
            for (uint64_t earlier_index = 0;
                 status == SXML_STATUS_OK && earlier_index < item_index;
                 earlier_index += 1) {
                sxml_item earlier = {.representation = 0};
                status = sxml_sequence_get_item(
                    value,
                    (sxml_item_request){.item_index = earlier_index,
                                        .error_record = context->error_record},
                    &earlier);
                if (status == SXML_STATUS_OK) {
                    status = sxml_sequence_builder_append_item(builder, earlier);
                }
            }
        }
        if (status == SXML_STATUS_OK && builder != NULL) {
            status = sxml_sequence_builder_append_sequence(builder, items,
                                                           context->error_record);
        }
        item_index += 1;
    }
    if (status == SXML_STATUS_OK && builder != NULL) {
        status = sxml_sequence_builder_finish(builder, functions);
    } else if (status == SXML_STATUS_OK) {
        sxml_sequence_retain(value);
        *functions = value;
    }
    sxml_sequence_builder_destroy(builder);
    return status;
}

/*
 * A call of a sequence of function items (XPath 4.0, section 4.6.3.1:
 * F(X, Y) is "for $FI in F return $FI(X, Y)"): a resumable body of the
 * evaluator's own, not a library row. Argument 0 holds the function items,
 * the others the arguments; each step calls the next function item, as
 * any dynamic call, and the results are concatenated in order.
 */
typedef struct sxml_call_each_state {
    uint64_t next_index;
    /* Owned. */
    sxml_sequence_builder *builder;
} sxml_call_each_state;

static sxml_status sxml_step_call_each(const sxml_native_step_request *request,
                                       sxml_native_step *step) {
    sxml_call_each_state *state = request->state;
    const sxml_function_call *call = request->call;
    sxml_status status = SXML_STATUS_OK;
    if (request->step_number == 0) {
        status = sxml_sequence_builder_create(
            call->dynamic_context->allocator,
            &(sxml_sequence_builder_configuration){.item_heap = call->item_heap},
            &state->builder);
    } else {
        status = sxml_sequence_builder_append_sequence(state->builder,
                                                       request->call_result,
                                                       call->error_record);
        sxml_sequence_release(request->call_result);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_sequence functions = call->arguments.sequences[0];
    sxml_item function_item = {.representation = 0};
    status = sxml_sequence_get_item(
        functions,
        (sxml_item_request){.item_index = state->next_index,
                            .error_record = call->error_record},
        &function_item);
    if (status == SXML_STATUS_INDEX_OUT_OF_RANGE) {
        sxml_sequence result = sxml_sequence_empty();
        status = sxml_sequence_builder_finish(state->builder, &result);
        if (status == SXML_STATUS_OK) {
            *step = (sxml_native_step){.step_kind = SXML_NATIVE_STEP_KIND_FINISH,
                                       .result = result};
        }
        return status;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    state->next_index += 1;
    *step = (sxml_native_step){
        .step_kind = SXML_NATIVE_STEP_KIND_CALL,
        .result = sxml_sequence_empty(),
        .function_item = function_item,
        .arguments = {.sequences = call->arguments.sequences + 1,
                      .sequence_count = call->arguments.sequence_count - 1}};
    return SXML_STATUS_OK;
}

static void sxml_release_call_each_state(void *state) {
    sxml_call_each_state *call_each = state;
    sxml_sequence_builder_destroy(call_each->builder);
    call_each->builder = NULL;
}

static const sxml_resumable_native_body sxml_call_each_body = {
    .step = sxml_step_call_each,
    .release_state = sxml_release_call_each_state,
    .state_byte_count = sizeof(sxml_call_each_state),
    .state_alignment = alignof(sxml_call_each_state)};

static const sxml_native_function sxml_call_each_row = {
    .function_namespace = SXML_NAMESPACE_FUNCTIONS,
    .properties = SXML_NATIVE_FUNCTION_CALLS_FUNCTION_ITEMS,
    .local_name = SXML_BYTE_VIEW_INITIALIZER("dynamic-call"),
    .parameters = {.function_parameters = NULL, .function_parameter_count = 0},
    .result_type = SXML_BYTE_VIEW_INITIALIZER("item()*"),
    .call = NULL,
    .resumable_body = &sxml_call_each_body};

/* DYNAMIC_CALL (XPath 4.0, section 4.6.3.1). */
static sxml_status sxml_start_dynamic_call(sxml_dynamic_context *context,
                                           const sxml_ir_dynamic_call *dynamic_call) {
    sxml_sequence function_value = sxml_sequence_empty();
    sxml_status status =
        sxml_machine_read_atom(context, dynamic_call->function_item, &function_value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (function_value.content.representation == SXML_ITEM_REPRESENTATION_ARRAY_CELL &&
        dynamic_call->arguments.atom_count == 1) {
        const sxml_ir_atom_view atoms = sxml_ir_unit_get_atoms(
            sxml_machine_top(context)->function->unit, dynamic_call->arguments);
        sxml_sequence index;
        status = sxml_machine_read_atom(context, atoms.atoms[0], &index);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_sequence member;
        const uint64_t offset = index.content.representation == SXML_ITEM_REPRESENTATION_INTEGER &&
                                index.content.payload.integer > 0
            ? (uint64_t)index.content.payload.integer - 1 : UINT64_MAX;
        if (offset != UINT64_MAX && (uint64_t)(size_t)offset == offset &&
            sxml_array_get_member(function_value.content,
                                  (size_t)offset, &member) == SXML_STATUS_OK) {
            /* The ordinary dynamic call would dispatch a CALL next. */
            status = sxml_dynamic_context_charge_steps(context, 1);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            sxml_sequence_retain(member);
            return sxml_machine_finish(context, member);
        }
    }
    sxml_sequence functions = sxml_sequence_empty();
    status = sxml_coerce_call_target(context, function_value, &functions);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_sequence_representation representation =
        sxml_sequence_get_representation(functions);
    if (representation == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        /* No function: the arguments are not needed. */
        return sxml_machine_finish(context, functions);
    }
    const size_t argument_count = dynamic_call->arguments.atom_count;
    sxml_sequence *arguments = NULL;
    if (representation == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        status = sxml_machine_copy_atoms(context, dynamic_call->arguments, &arguments);
        if (status != SXML_STATUS_OK) {
            sxml_sequence_release(functions);
            return status;
        }
        sxml_evaluator_task *task = sxml_machine_top(context);
        task->item_demand = sxml_expression_item_demand(task);
        /* functions owns the one item; the call takes it over. */
        sxml_machine_become_call(
            context, &(sxml_call_state){.function_item = functions.content,
                                        .callee = NULL,
                                        .native_function = NULL,
                                        .arguments = arguments,
                                        .argument_count = argument_count,
                                        .native_call = NULL});
        return SXML_STATUS_OK;
    }
    /* Several function items: the call-each body with the functions as
       its first argument. */
    void *memory = NULL;
    status = sxml_allocator_allocate(
        context->allocator,
        (sxml_allocation_request){.byte_count = (argument_count + 1) * sizeof(sxml_sequence),
                                  .alignment = alignof(sxml_sequence)},
        &memory);
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(functions);
        return status;
    }
    arguments = memory;
    arguments[0] = functions;
    size_t copied_count = 1;
    const sxml_ir_atom_view atoms = sxml_ir_unit_get_atoms(
        sxml_machine_top(context)->function->unit, dynamic_call->arguments);
    while (status == SXML_STATUS_OK && copied_count <= atoms.atom_count) {
        status = sxml_machine_copy_atom(context, atoms.atoms[copied_count - 1],
                                        &arguments[copied_count]);
        if (status == SXML_STATUS_OK) {
            copied_count += 1;
        }
    }
    if (status != SXML_STATUS_OK) {
        for (size_t value_index = 0; value_index < copied_count; value_index += 1) {
            sxml_sequence_release(arguments[value_index]);
        }
        sxml_allocator_release(context->allocator, memory);
        return status;
    }
    sxml_machine_become_call(
        context, &(sxml_call_state){.function_item = {.representation = 0},
                                    .callee = NULL,
                                    .native_function = &sxml_call_each_row,
                                    .arguments = arguments,
                                    .argument_count = copied_count,
                                    .native_call = NULL});
    return SXML_STATUS_OK;
}

static bool sxml_frame_type_guard(const sxml_item_heap *heap, const sxml_ir_coercion *coercion,
                                  sxml_sequence value) {
    const sxml_ir_type_guard guard = coercion->guard;
    const sxml_occurrence occurrence = coercion->sequence_type.occurrence;
    const sxml_item_representation representation = sxml_item_get_representation(value.content);
    if (representation == SXML_ITEM_REPRESENTATION_NONE) {
        return (occurrence & SXML_OCCURRENCE_ZERO) != 0;
    }
    if (guard.kind == SXML_IR_TYPE_GUARD_MAP || guard.kind == SXML_IR_TYPE_GUARD_ARRAY) {
        return representation == (guard.kind == SXML_IR_TYPE_GUARD_MAP
            ? SXML_ITEM_REPRESENTATION_MAP_CELL : SXML_ITEM_REPRESENTATION_ARRAY_CELL);
    }
    const bool any_node = guard.node_kind == SXML_NODE_KIND_ANY ||
                          guard.kind == SXML_IR_TYPE_GUARD_GENERIC_NODE;
    if (representation == SXML_ITEM_REPRESENTATION_VECTOR_CELL) {
        sxml_stored_node_span nodes;
        const bool allows_many = occurrence == SXML_OCCURRENCE_ONE_OR_MORE ||
                                 occurrence == SXML_OCCURRENCE_ZERO_OR_MORE;
        if (!sxml_sequence_read_stored_node_span(value, &nodes) ||
            (nodes.count > 1 && !allows_many)) {
            return false;
        }
        return any_node || (nodes.common_kind == guard.node_kind &&
            (guard.name.index == 0 || (guard.name.index == nodes.common_name.index &&
                                      nodes.tree->name_pool == sxml_item_heap_get_name_pool(heap))));
    }
    if (representation != SXML_ITEM_REPRESENTATION_NODE) {
        return guard.kind == SXML_IR_TYPE_GUARD_GENERIC_NODE &&
               representation == SXML_ITEM_REPRESENTATION_JSON_NODE_CELL;
    }
    if (any_node) {
        return true;
    }
    sxml_node_reference node;
    if (sxml_item_get_node(value.content, &node) != SXML_STATUS_OK ||
        (guard.name.index != 0 && node.tree->name_pool != sxml_item_heap_get_name_pool(heap))) {
        return false;
    }
    const sxml_node_test test = {.node_kind = (sxml_node_kind)guard.node_kind,
        .name_test = {.name_test_kind = guard.name.index == 0
                       ? SXML_NAME_TEST_KIND_ANY_NAME : SXML_NAME_TEST_KIND_EXPANDED_NAME,
                      .expanded_name = guard.name}};
    bool matches;
    return sxml_arena_test_simple_node(node, &test, &matches) && matches;
}

/* Expressions whose value needs no nested evaluation. */
static sxml_status sxml_make_leaf_value(sxml_dynamic_context *context,
    const sxml_ir_expression *expression,
                                        sxml_sequence *result) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_sequence value = sxml_sequence_empty();
    sxml_status status = SXML_STATUS_OK;
    switch (expression->expression_kind) {
    case SXML_IR_EXPRESSION_KIND_ATOM:
        return sxml_machine_copy_atom(context, expression->atom, result);
    case SXML_IR_EXPRESSION_KIND_SEQUENCE: {
        sxml_atom_values values;
        status = sxml_atom_values_read(context, expression->sequence, &values);
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_concatenate(
                context->item_heap,
                (sxml_sequence_view){.sequences = values.values,
                                     .sequence_count = values.value_count},
                result);
            sxml_atom_values_finalize(context, &values);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_BINARY: {
        sxml_binary_operands binary = {
            .binary_operator = expression->binary.operator,
            .raw_operands = {sxml_sequence_empty(), sxml_sequence_empty()},
            .namespace_bindings =
                expression->binary.namespace_bindings.namespace_binding_count != 0
                    ? sxml_ir_unit_get_namespace_bindings(sxml_machine_top(context)->function->unit,
                                                          expression->binary.namespace_bindings)
                    : sxml_dynamic_context_get_static_namespaces(context),
            .static_context = sxml_module_static_context(sxml_machine_top(context)->function->unit,
                                                         expression->binary.module_number)};
        status = sxml_machine_read_atom(context, expression->binary.left_operand,
                                        &binary.raw_operands[0]);
        if (status == SXML_STATUS_OK) {
            status = sxml_machine_read_atom(context, expression->binary.right_operand,
                                            &binary.raw_operands[1]);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_make_binary_value(context, &binary, result);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_UNARY: {
        status = sxml_machine_read_atom(context, expression->unary.operand, &value);
        sxml_sequence atomized = sxml_sequence_empty();
        if (status == SXML_STATUS_OK) {
            status = sxml_machine_atomize(context, value, &atomized);
        }
        if (status == SXML_STATUS_OK) {
            const sxml_unary_arithmetic_request request = {
                .operand = atomized, .error_record = context->error_record};
            status = expression->unary.operator == SXML_IR_UNARY_OPERATOR_MINUS
                         ? sxml_operator_make_unary_minus_value(context->item_heap,
                                                                &request, result)
                         : sxml_operator_make_unary_plus_value(context->item_heap,
                                                               &request, result);
            sxml_sequence_release(atomized);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION: {
        const sxml_ir_function *function = sxml_ir_unit_get_function(
            task->function->unit, expression->function_definition.function);
        sxml_atom_values values;
        status = sxml_atom_values_read(context, function->captured_variables, &values);
        sxml_item item = {.representation = 0};
        if (status == SXML_STATUS_OK) {
            status = sxml_evaluator_make_function_definition(
                context,
                &(sxml_function_definition_request){
                    .function = function,
                    .captured_values = {.sequences = values.values,
                                        .sequence_count = values.value_count}},
                &item);
            sxml_atom_values_finalize(context, &values);
        }
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(item);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_FUNCTION_REFERENCE: {
        sxml_item item = {.representation = 0};
        status = sxml_evaluator_make_function_reference(
            context,
            &(sxml_function_reference_request){
                .unit = task->function->unit,
                .function_reference = &expression->function_reference},
            &item);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(item);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_LOOKUP:
        return sxml_make_lookup_value(context, &expression->lookup, result);
    case SXML_IR_EXPRESSION_KIND_STEP:
        status = sxml_machine_read_atom(context, expression->step.origin, &value);
        if (status == SXML_STATUS_OK) {
            status = sxml_evaluator_make_step_value(
                context,
                &(sxml_step_request){.origin = value,
                                     .axis = expression->step.axis,
                                     .node_test = expression->step.node_test,
                                     .has_qualified_name_test =
                                         expression->step.has_qualified_name_test,
                                     .is_xnode_type_test = expression->step.is_xnode_type_test,
                                     .error_record = context->error_record},
                result);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER:
        status = sxml_machine_read_atom(context, expression->document_order.input,
                                        &value);
        if (status == SXML_STATUS_OK) {
            status = sxml_evaluator_make_document_order_value(
                context,
                &(sxml_document_order_request){.input = value,
                                               .error_record = context->error_record},
                result);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_CAST:
    case SXML_IR_EXPRESSION_KIND_CASTABLE:
        return sxml_make_cast_value(context, expression, result);
    case SXML_IR_EXPRESSION_KIND_INSTANCE_OF:
    case SXML_IR_EXPRESSION_KIND_TREAT: {
        status = sxml_machine_read_atom(context, expression->type_test.value, &value);
        sxml_type_match match = {.is_match = false};
        if (status == SXML_STATUS_OK) {
            status = sxml_evaluator_match_sequence_type(
                context,
                &(sxml_type_match_request){
                    .value = value,
                    .sequence_type = expression->type_test.sequence_type,
                    .error_record = context->error_record},
                &match);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_INSTANCE_OF) {
            *result = sxml_sequence_from_item(match.is_match ? sxml_atomic_item_true()
                                                             : sxml_atomic_item_false());
            return SXML_STATUS_OK;
        }
        if (!match.is_match) {
            return sxml_error_record_report(context->error_record, &sxml_treat_error);
        }
        sxml_sequence_retain(value);
        *result = value;
        return SXML_STATUS_OK;
    }
    case SXML_IR_EXPRESSION_KIND_COERCE:
        status = sxml_machine_read_atom(context, expression->coercion.value, &value);
        if (status == SXML_STATUS_OK && (expression->coercion.is_identity ||
            (expression->coercion.guard.kind != SXML_IR_TYPE_GUARD_NONE &&
             sxml_frame_type_guard(context->item_heap, &expression->coercion, value)))) {
            sxml_sequence_retain(value);
            *result = value;
            return SXML_STATUS_OK;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_evaluator_coerce(
                context,
                &(sxml_coercion_request){.value = value,
                                         .sequence_type = expression->coercion.sequence_type,
                                         .role = expression->coercion.role,
                                         .error_record = context->error_record},
                result);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR:
        return sxml_make_map_value(context, &expression->map_constructor, result);
    case SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR:
        return sxml_make_array_value(context, &expression->array_constructor,
                                     result);
    case SXML_IR_EXPRESSION_KIND_RAISE:
        return sxml_raise_error(context, &expression->raise);
    case SXML_IR_EXPRESSION_KIND_NONE:
    case SXML_IR_EXPRESSION_KIND_LET:
    case SXML_IR_EXPRESSION_KIND_CONDITIONAL:
    case SXML_IR_EXPRESSION_KIND_STATIC_CALL:
    case SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL:
    case SXML_IR_EXPRESSION_KIND_MAP:
    case SXML_IR_EXPRESSION_KIND_FILTER:
    case SXML_IR_EXPRESSION_KIND_QUANTIFIED:
    case SXML_IR_EXPRESSION_KIND_SORT:
    case SXML_IR_EXPRESSION_KIND_TRY_CATCH:
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ATTRIBUTE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_NAMESPACE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_COMMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_SHALLOW_COPY:
    case SXML_IR_EXPRESSION_KIND_APPLY_TEMPLATES:
    case SXML_IR_EXPRESSION_KIND_STREAM:
    case SXML_IR_EXPRESSION_KIND_GLOBAL_READ:
    case SXML_IR_EXPRESSION_KIND_MERGE:
    case SXML_IR_EXPRESSION_KIND_COUNT:
        break;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

/* A bounded, non-suspending MAP body. Resolve the IR once for the loop,
   then use the same frame and output builder for each item. */
enum { SXML_FUSED_MAP_MAX_EXPRESSIONS = 24 };

typedef struct sxml_fused_expression {
    const sxml_ir_expression *expression;
    sxml_ir_expression_index index;
} sxml_fused_expression;

typedef struct sxml_fused_map_step {
    sxml_fused_expression current;
    /* LET: the leaf to bind. An absent leaf denotes a tail identity LET. */
    sxml_fused_expression bound;
    uint8_t next;
    uint8_t alternative;
    uint8_t axis_continuation;
} sxml_fused_map_step;

typedef struct sxml_fused_map_plan {
    sxml_fused_map_step steps[SXML_FUSED_MAP_MAX_EXPRESSIONS];
    uint8_t count;
} sxml_fused_map_plan;

static bool sxml_fused_map_leaf(const sxml_ir_expression *expression) {
    if (expression->deferred_input.value != 0) {
        return false;
    }
    if (expression->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL) {
        return expression->item_demand == 0 &&
               sxml_expression_kind_is_leaf(expression->expression_kind);
    }
    return sxml_ir_call_is_frame_local(&expression->static_call);
}

/* The bound limits both the temporary plan size and the compiler's C
   recursion. Rejected bodies still use the ordinary evaluator stack. */
static bool sxml_plan_map_body(const sxml_ir_unit *unit, sxml_ir_expression_index index,
                               sxml_fused_map_plan *plan, uint8_t *entry) {
    if (plan->count == SXML_FUSED_MAP_MAX_EXPRESSIONS) {
        return false;
    }
    *entry = plan->count++;
    sxml_fused_map_step *step = &plan->steps[*entry];
    const sxml_ir_expression *expression = sxml_ir_unit_get_expression(unit, index);
    *step = (sxml_fused_map_step){.current = {.expression = expression, .index = index}};
    if (expression->deferred_input.value != 0 ||
        (expression->item_demand != 0 && expression->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL)) {
        return false;
    }
    if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_CONDITIONAL) {
        return sxml_plan_map_body(unit, expression->conditional.then_branch, plan, &step->next) &&
               sxml_plan_map_body(unit, expression->conditional.else_branch, plan, &step->alternative);
    }
    if (expression->expression_kind != SXML_IR_EXPRESSION_KIND_LET) {
        return sxml_fused_map_leaf(expression);
    }
    const sxml_ir_let *let = &expression->let;
    if (let->is_content || let->is_deferred) {
        return false;
    }
    if (let->returns_bound_value) {
        return sxml_plan_map_body(unit, let->bound_expression, plan, &step->next);
    }
    const sxml_ir_expression *bound = sxml_ir_unit_get_expression(unit, let->bound_expression);
    if (!sxml_fused_map_leaf(bound)) {
        return false;
    }
    step->bound = (sxml_fused_expression){.expression = bound, .index = let->bound_expression};
    if (!sxml_plan_map_body(unit, let->body, plan, &step->next)) {
        return false;
    }
    const sxml_forward_path *path = expression->forward_path;
    if (path != NULL && path->has_axis_count && path->continuation.value != 0) {
        for (uint8_t next = step->next; next != 0; next = plan->steps[next].next) {
            if (plan->steps[next].current.index.value == path->continuation.value) {
                step->axis_continuation = next;
                break;
            }
        }
    }
    return true;
}

static void sxml_machine_locate_error(sxml_dynamic_context *context, sxml_status status);

static void sxml_fused_error_at(sxml_dynamic_context *context, sxml_status status,
                                sxml_ir_expression_index index) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_ir_expression_index previous = task->expression;
    task->expression = index;
    sxml_machine_locate_error(context, status);
    task->expression = previous;
}

/* Expose the leaf's identity during evaluation for lexical context and
   diagnostics, then restore the MAP before its input or output advances. */
static sxml_status sxml_run_fused_leaf(sxml_dynamic_context *context,
                                      sxml_fused_expression leaf, sxml_sequence *result) {
    const sxml_ir_expression_index previous = sxml_machine_top(context)->expression;
    const uint64_t previous_demand = sxml_machine_top(context)->item_demand;
    sxml_machine_top(context)->expression = leaf.index;
    const sxml_ir_expression *expression = leaf.expression;
    sxml_status status;
    if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL) {
        sxml_machine_top(context)->item_demand = expression->item_demand;
        status = sxml_static_leaf_value(context, &expression->static_call, result);
    } else {
        status = sxml_make_leaf_value(context, expression, result);
    }
    if (status != SXML_STATUS_OK && expression->source_span.line_number != 0) {
        sxml_machine_locate_error(context, status);
    }
    sxml_machine_top(context)->expression = previous;
    sxml_machine_top(context)->item_demand = previous_demand;
    return status;
}

static bool sxml_read_register_text(sxml_dynamic_context *context,
                                    const sxml_register_plan *plan, sxml_sequence *result);
static bool sxml_read_axis_count(sxml_dynamic_context *context, const sxml_forward_path *path,
                                     sxml_sequence *result, sxml_status *status);

static sxml_status sxml_run_fused_body(sxml_dynamic_context *context,
                                      const sxml_fused_map_plan *plan, uint8_t entry,
                                      sxml_sequence *result) {
    for (uint8_t index = entry;;) {
        const sxml_fused_map_step *step = &plan->steps[index];
        const sxml_ir_expression *expression = step->current.expression;
        sxml_status status = sxml_dynamic_context_charge_steps(context, 1);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_register_plan *physical = expression->register_plan;
        if (physical != NULL && (physical->reduction == SXML_REGISTER_STRING_LENGTH ||
                                 physical->reduction == SXML_REGISTER_STRING_CONTAINS) &&
            sxml_read_register_text(context, physical, result)) {
            return SXML_STATUS_OK;
        }
        const sxml_forward_path *path = expression->forward_path;
        if (path != NULL && path->has_axis_count &&
            (path->continuation.value == 0 || step->axis_continuation != 0) &&
            sxml_read_axis_count(context, path, result, &status)) {
            if (status != SXML_STATUS_OK || path->continuation.value == 0) {
                return status;
            }
            sxml_machine_bind(context,
                (sxml_slot_binding){.frame_base = sxml_machine_top(context)->frame_base, .slot = path->result_slot},
                *result);
            index = step->axis_continuation;
            continue;
        }
        if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
            if (step->bound.expression != NULL) {
                sxml_sequence value = {0};
                status = sxml_dynamic_context_charge_steps(context, 1);
                if (status == SXML_STATUS_OK) {
                    status = sxml_run_fused_leaf(context, step->bound, &value);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_dynamic_context_charge_steps(context, 1);
                }
                if (status != SXML_STATUS_OK) {
                    sxml_sequence_release(value);
                    if (expression->source_span.line_number != 0) {
                        sxml_fused_error_at(context, status, step->current.index);
                    }
                    return status;
                }
                sxml_machine_bind(context,
                    (sxml_slot_binding){.frame_base = sxml_machine_top(context)->frame_base,
                                        .slot = expression->let.variable}, value);
            }
            index = step->next;
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_CONDITIONAL) {
            sxml_sequence condition;
            status = sxml_machine_read_atom(context, expression->conditional.condition, &condition);
            sxml_effective_boolean_value ebv = {0};
            if (status == SXML_STATUS_OK) {
                status = sxml_evaluator_compute_effective_boolean_value(
                    condition, context->error_record, &ebv);
            }
            if (status != SXML_STATUS_OK) {
                sxml_fused_error_at(context, status, step->current.index);
                return status;
            }
            index = ebv.is_true ? step->next : step->alternative;
        } else {
            return sxml_run_fused_leaf(context, step->current, result);
        }
    }
}

typedef struct sxml_fused_membership {
    sxml_item map;
    sxml_ir_slot key;
    sxml_ir_slot membership;
    sxml_ir_slot negation;
} sxml_fused_membership;

static bool sxml_fused_native_is(const sxml_ir_expression *expression,
                                 sxml_native_function_view library,
                                 sxml_byte_view name) {
    if (expression == NULL || expression->expression_kind != SXML_IR_EXPRESSION_KIND_STATIC_CALL ||
        expression->static_call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
        return false;
    }
    const sxml_native_function *target = expression->static_call.target.native_function;
    for (size_t i = 0; i < library.native_function_count; ++i) {
        const sxml_native_function *row = &library.native_functions[i];
        if (row == target) {
            return sxml_byte_view_equals(row->local_name, name);
        }
    }
    return false;
}

static bool sxml_atom_reads_slot(sxml_ir_atom atom, sxml_ir_slot slot) {
    return atom.atom_kind == SXML_IR_ATOM_KIND_SLOT && atom.slot.value == slot.value;
}

/* Recognize a filter lowered to a MAP of the input item or (). The plan
   is still available for all values the integer shortcut cannot handle. */
static sxml_fused_membership sxml_plan_map_membership(sxml_dynamic_context *context,
                                                     const sxml_ir_map *map,
                                                     const sxml_fused_map_plan *plan) {
    sxml_fused_membership result = {0};
    const sxml_fused_map_step *key = &plan->steps[0];
    const sxml_ir_expression *coerce = key->bound.expression;
    if (map->focus.context_position.value != 0 || map->focus.context_size.value != 0 ||
        coerce == NULL || coerce->expression_kind != SXML_IR_EXPRESSION_KIND_COERCE ||
        coerce->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT ||
        coerce->coercion.sequence_type.item_type.index != SXML_TYPE_XS_ANY_ATOMIC_TYPE ||
        coerce->coercion.sequence_type.occurrence != SXML_OCCURRENCE_EXACTLY_ONE ||
        !sxml_atom_reads_slot(coerce->coercion.value, map->focus.context_value)) {
        return result;
    }
    const sxml_fused_map_step *membership = &plan->steps[key->next];
    if (!sxml_fused_native_is(membership->bound.expression, sxml_function_library_map,
                             SXML_BYTE_VIEW_FROM_LITERAL("contains"))) {
        return result;
    }
    const sxml_ir_unit *unit = sxml_machine_top(context)->function->unit;
    const sxml_ir_atom_view args = sxml_ir_unit_get_atoms(
        unit, membership->bound.expression->static_call.arguments);
    if (args.atom_count != 2 || !sxml_atom_reads_slot(args.atoms[1], key->current.expression->let.variable)) {
        return result;
    }
    const sxml_fused_map_step *branch = &plan->steps[membership->next];
    sxml_ir_slot condition = membership->current.expression->let.variable;
    sxml_ir_slot negation = {0};
    if (sxml_fused_native_is(branch->bound.expression, sxml_function_library_sequence,
                             SXML_BYTE_VIEW_FROM_LITERAL("not"))) {
        const sxml_ir_atom_view not_args = sxml_ir_unit_get_atoms(
            unit, branch->bound.expression->static_call.arguments);
        if (not_args.atom_count != 1 || !sxml_atom_reads_slot(not_args.atoms[0], condition)) {
            return result;
        }
        negation = branch->current.expression->let.variable;
        condition = negation;
        branch = &plan->steps[branch->next];
    }
    if (branch->current.expression->expression_kind != SXML_IR_EXPRESSION_KIND_CONDITIONAL ||
        !sxml_atom_reads_slot(branch->current.expression->conditional.condition, condition)) {
        return result;
    }
    const sxml_ir_expression *yes = plan->steps[branch->next].current.expression;
    const sxml_ir_expression *no = plan->steps[branch->alternative].current.expression;
    if (yes->expression_kind != SXML_IR_EXPRESSION_KIND_ATOM ||
        !sxml_atom_reads_slot(yes->atom, map->focus.context_value) ||
        no->expression_kind != SXML_IR_EXPRESSION_KIND_SEQUENCE || no->sequence.atom_count != 0) {
        return result;
    }
    const sxml_ir_atom map_atom = args.atoms[0];
    const sxml_evaluator_slot *slot = NULL;
    if (sxml_atom_reads_slot(map_atom, map->focus.context_value) ||
        sxml_atom_reads_slot(map_atom, key->current.expression->let.variable) ||
        sxml_atom_reads_slot(map_atom, membership->current.expression->let.variable) ||
        sxml_atom_reads_slot(map_atom, negation) ||
        sxml_machine_find_slot(context, map_atom, &slot) != SXML_STATUS_OK ||
        slot == NULL || slot->slot_state != SXML_EVALUATOR_SLOT_STATE_BOUND ||
        slot->value.content.representation != SXML_ITEM_REPRESENTATION_MAP_CELL ||
        slot->value.content.type_or_node_index != SXML_TYPE_MAP) {
        return result;
    }
    return (sxml_fused_membership){.map = slot->value.content,
        .key = key->current.expression->let.variable,
        .membership = membership->current.expression->let.variable, .negation = negation};
}

static sxml_status sxml_run_fused_membership(sxml_dynamic_context *context,
                                            const sxml_fused_membership *membership,
                                            sxml_item item, sxml_sequence *result) {
    sxml_status status = sxml_dynamic_context_charge_steps(
        context, membership->negation.value != 0 ? 11 : 8);
    bool found;
    if (status == SXML_STATUS_OK) {
        status = sxml_map_has_key(membership->map, item, &found);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const size_t frame_base = sxml_machine_top(context)->frame_base;
    sxml_machine_bind(context,
        (sxml_slot_binding){.frame_base = frame_base, .slot = membership->key},
        (sxml_sequence){.content = item});
    sxml_machine_bind(context,
        (sxml_slot_binding){.frame_base = frame_base, .slot = membership->membership},
        (sxml_sequence){.content = found ? sxml_atomic_item_true() : sxml_atomic_item_false()});
    const bool keep = membership->negation.value != 0 ? !found : found;
    if (membership->negation.value != 0) {
        sxml_machine_bind(context,
            (sxml_slot_binding){.frame_base = frame_base, .slot = membership->negation},
            (sxml_sequence){.content = keep ? sxml_atomic_item_true() : sxml_atomic_item_false()});
    }
    *result = keep ? (sxml_sequence){.content = item} : (sxml_sequence){0};
    return SXML_STATUS_OK;
}

static sxml_status sxml_try_fused_map(sxml_dynamic_context *context,
                                     const sxml_ir_map *map, bool *handled) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_fused_map_plan plan;
    plan.count = 0;
    uint8_t entry;
    *handled = sxml_plan_map_body(task->function->unit, map->body, &plan, &entry);
    if (!*handled) {
        return SXML_STATUS_OK;
    }
    const sxml_fused_membership membership = sxml_plan_map_membership(context, map, &plan);

    /* A tail MAP in a plain MAP body can write to the parent's builder.
       Both loops consume every result and preserve input and output order. */
    const size_t output_distance = task->feeds_parent_map ? 1 : 0;
    for (;;) {
        task = sxml_machine_top(context);
        sxml_loop_state *loop = &task->details.loop;
        sxml_iteration_step item;
        sxml_status status = sxml_sequence_iterator_next(&loop->iterator, context->error_record, &item);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!item.has_item) {
            return sxml_loop_finish(context);
        }
        loop->position += 1;
        sxml_machine_bind_focus(context,
            &(sxml_focus_binding){.frame_base = task->frame_base,
                                  .focus = map->focus,
                                  .value = sxml_sequence_from_item(item.item),
                                  .position = loop->position,
                                  .size = loop->size});
        sxml_sequence value = {0};
        status = membership.key.value != 0 &&
                 item.item.representation == SXML_ITEM_REPRESENTATION_INTEGER
            ? sxml_run_fused_membership(context, &membership, item.item, &value)
            : sxml_run_fused_body(context, &plan, entry, &value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        /* The ordinary MAP would resume for one charged step to append
           the result and advance to its next item. */
        status = sxml_dynamic_context_charge_steps(context, 1);
        if (status != SXML_STATUS_OK) {
            sxml_sequence_release(value);
            return status;
        }
        sxml_evaluator_task *output = sxml_machine_top(context) - output_distance;
        status = sxml_loop_append(context, &output->details.loop, value);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
}

/* Turns the EXPRESSION task on top into the PART task of the evaluator
   part that claims kind (D101), which steps from the next turn of the
   loop; SXML_STATUS_UNSUPPORTED_FEATURE when no part (or more than one)
   claims it. */
static sxml_status sxml_machine_start_part_kind(sxml_dynamic_context *context,
                                                sxml_ir_expression_kind kind) {
    /* The parts of the unit's language (D227): a module that links no
       XSLT links no part only XSLT lowers to. */
    const sxml_ir_unit *unit = sxml_machine_top(context)->function->unit;
    const sxml_evaluator_part_step_function step = sxml_evaluator_find_kind_handler(
        unit->evaluator_parts != NULL ? unit->evaluator_parts : sxml_evaluator_xpath_parts(),
        kind);
    if (step == NULL) {
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    sxml_evaluator_task *task = sxml_machine_top(context);
    task->task_kind = SXML_EVALUATOR_TASK_KIND_PART;
    task->phase = 0;
    task->details.part = (sxml_evaluator_part_task_state){
        .step = step, .release_state = NULL, .state = NULL};
    return SXML_STATUS_OK;
}

/* --------------------------------------------------- Global reads */

/*
 * GLOBAL_READ (D234): its global is computed first if it is ABSENT and
 * has an initializer (src/evaluator_global.c, phase 1 takes the empty
 * value), then the body replaces it (tail). A global BEING_COMPUTED is a
 * circularity: XTDE0640 in a unit whose parts evaluate templates (XSLT,
 * 9.11; D227), XQDY0054 otherwise (XQuery 4.0, 5.16). A global without
 * initializer, or a unit without a global table, leaves the body's own
 * read to raise what it raises.
 */
static sxml_status sxml_machine_step_global_read(sxml_dynamic_context *context,
                                                 const sxml_ir_global_read *read) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    if (task->phase == 1) {
        sxml_sequence_release(sxml_machine_take_value(context));
        task->phase = 0;
        task->expression = read->body;
        return SXML_STATUS_OK;
    }
    const sxml_ir_unit *unit = task->function->unit;
    sxml_evaluator_slot *slot = sxml_global_read_slot(context, task->function, read);
    if (slot != NULL && slot->slot_state == SXML_EVALUATOR_SLOT_STATE_BEING_COMPUTED) {
        const bool is_xslt =
            unit->evaluator_parts != NULL &&
            sxml_evaluator_find_kind_handler(unit->evaluator_parts,
                                             SXML_IR_EXPRESSION_KIND_APPLY_TEMPLATES) != NULL;
        return sxml_error_record_report(context->error_record,
                                        is_xslt ? &sxml_circular_xslt_variable_error
                                                : &sxml_circular_variable_error);
    }
    if (slot == NULL || slot->slot_state == SXML_EVALUATOR_SLOT_STATE_BOUND ||
        sxml_ir_unit_get_global_variable(unit, read->global)->initializer.value == 0) {
        task->expression = read->body;
        return SXML_STATUS_OK;
    }
    const sxml_evaluator_global_table *table = sxml_evaluator_find_global_table(context, unit);
    task->phase = 1;
    return sxml_evaluator_compute_global(
        context, (sxml_evaluator_global_request){
                     .table_index = (size_t)(table - context->global_tables),
                     .global_number = read->global.value});
}

/* A deferred local binding is invisible to ordinary reads. Its consumer
   requests the producer in the original frame, on this same machine. */
static void sxml_machine_defer_binding(sxml_dynamic_context *context,
                                        const sxml_ir_let *let) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_evaluator_slot *slot = sxml_machine_write_slot(context, task->frame_base + let->variable.value - 1);
    sxml_sequence_release(slot->value);
    *slot = (sxml_evaluator_slot){.slot_state = SXML_EVALUATOR_SLOT_STATE_DEFERRED,
                                 .deferred_expression = let->bound_expression};
}

typedef struct sxml_deferred_native_call {
    sxml_function_call call;
    sxml_sequence arguments[4];
} sxml_deferred_native_call;

static sxml_status sxml_read_deferred_native_call(sxml_dynamic_context *context,
                                                  sxml_ir_atom_list arguments,
                                                  sxml_deferred_native_call *native) {
    const sxml_ir_atom_view atoms = sxml_ir_unit_get_atoms(
        sxml_machine_top(context)->function->unit, arguments);
    if (atoms.atom_count > sizeof(native->arguments) / sizeof(native->arguments[0])) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    native->arguments[0] = sxml_sequence_empty();
    for (size_t index = 1; index < atoms.atom_count; index += 1) {
        const sxml_status status = sxml_machine_read_atom(context, atoms.atoms[index],
                                                          &native->arguments[index]);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    native->call = (sxml_function_call){.item_heap = context->item_heap,
                                        .dynamic_context = context,
                                        .error_record = context->error_record,
                                        .arguments = {.sequences = native->arguments,
                                                      .sequence_count = atoms.atom_count}};
    return SXML_STATUS_OK;
}

/* A producer must yield from the very task pushed by the reader. LET and
   GLOBAL_READ replace themselves at the tail, so a native call behind
   either can yield without suspending any extra frames. */
static bool sxml_deferred_producer_can_yield(sxml_dynamic_context *context,
                                            sxml_ir_expression_index index) {
    const sxml_ir_unit *unit = sxml_machine_top(context)->function->unit;
    bool follows_let = false;
    const sxml_native_function *row = NULL;
    for (;;) {
        const sxml_ir_expression *expression = sxml_ir_unit_get_expression(unit, index);
        if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
            follows_let = true;
            index = expression->let.body;
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_GLOBAL_READ) {
            index = expression->global_read.body;
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL &&
                   expression->static_call.target.target_kind == SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
            row = expression->static_call.target.native_function;
            break;
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL && !follows_let) {
            /* A direct named native function also replaces its call task.
               Only probe a function item whose binding has already run. */
            sxml_sequence value = sxml_sequence_empty();
            sxml_function_item_description description;
            if (sxml_machine_peek_atom(context, expression->dynamic_call.function_item, &value) &&
                sxml_sequence_get_representation(value) == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
                sxml_function_item_describe(value.content, &description) == SXML_STATUS_OK &&
                description.body.operations == &sxml_native_function_body_operations) {
                row = description.body.state;
            }
            break;
        } else {
            return false;
        }
    }
    return row != NULL && row->resumable_body != NULL && row->resumable_body->produces_items;
}

typedef struct sxml_cursor_call {
    sxml_ir_expression_index producer;
    const sxml_native_function *reader;
    sxml_sequence_view arguments;
    sxml_cursor_selection selection;
    const sxml_forward_path *path;
    sxml_node_reference path_root;
} sxml_cursor_call;

static sxml_status sxml_start_cursor_call(sxml_dynamic_context *context, sxml_cursor_call call) {
    const bool uses_path = call.path != NULL;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        context->allocator, (sxml_allocation_request){
            .byte_count = uses_path ? sizeof(sxml_path_sequence_cursor) : sizeof(sxml_sequence_cursor),
            .alignment = uses_path ? alignof(sxml_path_sequence_cursor) : alignof(sxml_sequence_cursor)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_sequence_cursor *cursor = memory;
    sxml_evaluator_task *task = sxml_machine_top(context);
    task->item_demand = sxml_expression_item_demand(task);
    sxml_cursor_selection selection = call.selection;
    const uint64_t demand = task->item_demand;
    if (selection.stride != 0 && !selection.reverses_result && demand != 0 &&
        selection.first_position <= selection.last_position &&
        demand - 1 <= (selection.last_position - selection.first_position) / selection.stride) {
        selection.last_position = selection.first_position + (demand - 1) * selection.stride;
    }
    *cursor = (sxml_sequence_cursor){.selection = selection};
    if (uses_path) {
        sxml_path_sequence_cursor *path_cursor = memory;
        cursor->path_state = &path_cursor->state;
        path_cursor->state.path = *call.path;
        sxml_register_path_open(&path_cursor->state.producer, call.path_root, call.path);
    } else {
        cursor->producer = sxml_expression_task(task->function, task->frame_base, call.producer);
        cursor->producer.output_cursor = cursor;
        cursor->has_saved_task = true;
    }
    task->input_cursor = cursor;
    sxml_sequence *arguments = NULL;
    if (call.arguments.sequence_count != 0) {
        memory = NULL;
        status = sxml_allocator_allocate_array(context->allocator,
            (sxml_array_allocation_request){.element_count = call.arguments.sequence_count,
                                            .element_size = sizeof(sxml_sequence),
                                            .element_alignment = alignof(sxml_sequence)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        arguments = memory;
        for (size_t index = 0; index < call.arguments.sequence_count; index += 1) {
            arguments[index] = call.arguments.sequences[index];
            sxml_sequence_retain(arguments[index]);
        }
    }
    sxml_machine_become_call(context, &(sxml_call_state){.native_function = call.reader,
                                                        .arguments = arguments,
                                                        .argument_count = call.arguments.sequence_count});
    return SXML_STATUS_OK;
}

static sxml_status sxml_filter_cursor_selection(sxml_dynamic_context *context,
                                                const sxml_ir_filter *filter,
                                                sxml_cursor_selection *selection) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_position_interval positions;
    if (task->has_prepared_predicate) {
        const sxml_sequence value = task->prepared_predicate;
        const sxml_sequence_representation kind = sxml_sequence_get_representation(value);
        if (kind == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
            positions = (sxml_position_interval){.first_position = 1};
        } else if (kind == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
                   sxml_item_get_representation(value.content) == SXML_ITEM_REPRESENTATION_INTEGER) {
            positions = (sxml_position_interval){.first_position = value.content.payload.integer,
                                                  .last_position = value.content.payload.integer};
        } else if (sxml_is_predicate_range(value)) {
            const sxml_status status = sxml_predicate_range_bounds(value, context->error_record,
                                                                   &positions);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        } else {
            return SXML_STATUS_OK;
        }
    } else {
        sxml_positional_filter positional;
        sxml_filter_find_positions(context, filter, &positional);
        if (!positional.is_positional || (positional.positions.last_position == INT64_MAX &&
                                          sxml_expression_item_demand(task) == 0)) {
            return SXML_STATUS_OK;
        }
        positions = positional.positions;
    }
    *selection = (sxml_cursor_selection){
        .first_position = positions.first_position < 1 ? 1 : (uint64_t)positions.first_position,
        .last_position = positions.last_position < 1 ? 0 : (uint64_t)positions.last_position,
        .stride = 1};
    return SXML_STATUS_OK;
}

/* A producer of unknown cardinality may be empty, so do not evaluate its
   predicate in advance. A bound already in the frame can still be used
   when recognizing it needs no call, coercion, or new evaluation. */
static uint64_t sxml_filter_input_demand(sxml_dynamic_context *context,
                                         const sxml_ir_filter *filter) {
    sxml_positional_filter positional;
    sxml_filter_find_positions(context, filter, &positional);
    if (positional.is_positional) {
        if (positional.positions.last_position == INT64_MAX) {
            return 0;
        }
        return positional.positions.last_position > 1 ?
            (uint64_t)positional.positions.last_position : 1;
    }
    if (filter->focus.context_value.value != 0 || filter->focus.context_position.value != 0) {
        return 0;
    }
    const sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_ir_expression *predicate =
        sxml_ir_unit_get_expression(task->function->unit, filter->predicate);
    sxml_sequence value = sxml_sequence_empty();
    if (predicate->expression_kind == SXML_IR_EXPRESSION_KIND_BINARY &&
        predicate->binary.operator == SXML_IR_BINARY_OPERATOR_RANGE) {
        sxml_sequence first = sxml_sequence_empty();
        if (!sxml_machine_peek_atom(context, predicate->binary.left_operand, &first) ||
            sxml_sequence_get_representation(first) != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
            sxml_item_get_representation(first.content) != SXML_ITEM_REPRESENTATION_INTEGER ||
            !sxml_machine_peek_atom(context, predicate->binary.right_operand, &value) ||
            sxml_sequence_get_representation(value) != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
            sxml_item_get_representation(value.content) != SXML_ITEM_REPRESENTATION_INTEGER) {
            return 0;
        }
        return value.content.payload.integer >= first.content.payload.integer &&
                value.content.payload.integer > 1 ? (uint64_t)value.content.payload.integer : 1;
    }
    if (predicate->expression_kind != SXML_IR_EXPRESSION_KIND_ATOM ||
        !sxml_machine_peek_atom(context, predicate->atom, &value)) {
        return 0;
    }
    if (sxml_is_predicate_range(value)) {
        sxml_position_interval positions;
        if (sxml_predicate_range_bounds(value, NULL, &positions) == SXML_STATUS_OK) {
            return positions.last_position > 1 ? (uint64_t)positions.last_position : 1;
        }
    }
    uint64_t demand = 0;
    if (sxml_sequence_get_representation(value) == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_atomic_item_is_numeric(value.content) &&
        sxml_numeric_position_demand(value.content, &demand) == SXML_STATUS_OK) {
        return demand;
    }
    return 0;
}

enum {
    SXML_EXPRESSION_PHASE_PREPARING_PREDICATE = 16,
    SXML_EXPRESSION_PHASE_READING_DEFERRED_INPUT = 17,
};

typedef struct sxml_deferred_input_step {
    bool is_handled;
} sxml_deferred_input_step;

static bool sxml_read_register_root(sxml_dynamic_context *context, sxml_ir_atom atom,
                                     sxml_node_reference *root) {
    sxml_sequence input;
    return sxml_machine_peek_atom(context, atom, &input) &&
           input.content.representation == SXML_ITEM_REPRESENTATION_NODE &&
           sxml_item_get_node(input.content, root) == SXML_STATUS_OK && root->namespace_number == 0 &&
           root->tree->is_completed_arena &&
           root->tree->name_pool == sxml_item_heap_get_name_pool(context->item_heap);
}

static bool sxml_prepare_path_cursor(sxml_dynamic_context *context,
    sxml_ir_expression_index producer, sxml_forward_path *path, sxml_node_reference *root) {
    const sxml_ir_unit *unit = sxml_machine_top(context)->function->unit;
    uint64_t remaining;
    return sxml_ir_describe_path_producer(unit, producer, path) &&
           sxml_read_register_root(context, path->input, root) &&
           context->maximum_evaluation_depth == SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH &&
           context->maximum_frame_slot_count == 0 &&
           sxml_dynamic_context_plan_budget(context, &remaining) &&
           128 + (uint64_t)root->tree->node_count * 8 <= remaining;
}

static sxml_status sxml_machine_read_deferred_input(sxml_dynamic_context *context,
                                                    const sxml_ir_expression *expression,
                                                    sxml_deferred_input_step *outcome) {
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_evaluator_slot *slot = NULL;
    const sxml_status status = sxml_machine_find_slot(
        context, sxml_ir_slot_atom(expression->deferred_input), &slot);
    if (status != SXML_STATUS_OK || slot == NULL ||
        slot->slot_state != SXML_EVALUATOR_SLOT_STATE_DEFERRED) {
        return status;
    }
    outcome->is_handled = true;
    if (task->phase == SXML_EXPRESSION_PHASE_READING_DEFERRED_INPUT) {
        sxml_machine_bind(context, (sxml_slot_binding){.frame_base = task->frame_base,
                                                       .slot = expression->deferred_input},
                          sxml_machine_take_value(context));
        task->phase = 0;
        return SXML_STATUS_OK;
    }
    if (task->phase == 0 && expression->has_nonempty_deferred_input &&
        expression->filter.focus.context_value.value == 0 &&
        expression->filter.focus.context_position.value == 0) {
        task->phase = SXML_EXPRESSION_PHASE_PREPARING_PREDICATE;
        const sxml_evaluator_task predicate = sxml_expression_task(task->function, task->frame_base,
                                                                   expression->filter.predicate);
        return sxml_machine_push_operand(context, &predicate);
    }
    if (task->phase == SXML_EXPRESSION_PHASE_PREPARING_PREDICATE) {
        task->prepared_predicate = sxml_machine_take_value(context);
        task->has_prepared_predicate = true;
    }
    const sxml_ir_expression_index producer = slot->deferred_expression;
    sxml_forward_path path;
    sxml_node_reference path_root = {0};
    const bool uses_path = sxml_prepare_path_cursor(context, producer, &path, &path_root);
    const bool can_pull = uses_path || sxml_deferred_producer_can_yield(context, producer);
    sxml_cursor_selection selection = {0};
    uint64_t demand = 0;
    sxml_status demand_status = SXML_STATUS_OK;
    if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL) {
        const sxml_ir_static_call *call = &expression->static_call;
        const sxml_native_function *row = call->target.native_function;
        sxml_deferred_native_call native;
        demand_status = sxml_read_deferred_native_call(context, call->arguments, &native);
        if (demand_status == SXML_STATUS_OK && can_pull) {
            if (row->resumable_body != NULL && row->resumable_body->pulls_input) {
                return sxml_start_cursor_call(context, (sxml_cursor_call){.producer = producer,
                    .reader = row, .arguments = native.call.arguments,
                    .path = uses_path ? &path : NULL, .path_root = path_root});
            }
            if (row->select_input_positions != NULL) {
                demand_status = row->select_input_positions(&native.call, &selection);
            }
        }
        if (demand_status == SXML_STATUS_OK && selection.stride == 0 && row->input_demand != NULL) {
            demand_status = row->input_demand(&native.call, &demand);
        }
    } else {
        if (can_pull) {
            demand_status = sxml_filter_cursor_selection(context, &expression->filter, &selection);
        }
        if (demand_status == SXML_STATUS_OK && selection.stride == 0) {
            if (task->has_prepared_predicate) {
                demand_status = sxml_prepared_predicate_demand(context, task->prepared_predicate, &demand);
            } else {
                demand = sxml_filter_input_demand(context, &expression->filter);
            }
        }
    }
    if (demand_status != SXML_STATUS_OK) {
        return demand_status;
    }
    if (selection.stride != 0) {
        return sxml_start_cursor_call(context, (sxml_cursor_call){.producer = producer,
            .reader = &sxml_cursor_select_function, .selection = selection,
            .path = uses_path ? &path : NULL, .path_root = path_root});
    }
    sxml_evaluator_task operand = sxml_expression_task(task->function, task->frame_base, producer);
    operand.item_demand = demand;
    task->phase = SXML_EXPRESSION_PHASE_READING_DEFERRED_INPUT;
    return sxml_machine_push_operand(context, &operand);
}

static bool sxml_fits_helper_frames(const sxml_dynamic_context *context, const sxml_forward_path *path) {
    return path->helper_depth == 0 ||
           (context->maximum_frame_slot_count == 0 &&
            context->evaluation_depth <= context->maximum_evaluation_depth &&
            path->helper_depth <= context->maximum_evaluation_depth - context->evaluation_depth);
}

static bool sxml_read_axis_count(sxml_dynamic_context *context, const sxml_forward_path *path,
                                     sxml_sequence *result, sxml_status *status) {
    uint64_t remaining;
    if (!sxml_fits_helper_frames(context, path) || !sxml_dynamic_context_plan_budget(context, &remaining) ||
        context->maximum_evaluation_depth != SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH) {
        return false;
    }
    const sxml_forward_path_step step = path->steps[0];
    sxml_node_reference root;
    if (!sxml_read_register_root(context, path->input, &root)) {
        sxml_sequence input;
        sxml_stored_node_span origins;
        if (path->helper_depth != 0 || (step.axis != SXML_AXIS_CHILD && step.axis != SXML_AXIS_ATTRIBUTE) ||
            !sxml_machine_peek_atom(context, path->input, &input) ||
            !sxml_sequence_read_stored_node_span(input, &origins) || !origins.is_document_ordered ||
            !origins.tree->is_completed_arena ||
            origins.tree->name_pool != sxml_item_heap_get_name_pool(context->item_heap) ||
            128 + (uint64_t)origins.tree->node_count * 2 > remaining) {
            return false;
        }
        /* Each child or attribute belongs to one origin. The ordered
           span certifies distinct origins even when their subtrees overlap. */
        uint64_t examined;
        const uint32_t count = sxml_evaluator_count_axis_span(&(sxml_axis_span_count_request){
            .tree = origins.tree, .origins = {.numbers = origins.numbers, .count = origins.count},
            .axis = step.axis, .name = step.name, .matches_nodes = path->axis_count_matches_nodes}, &examined);
        *status = sxml_dynamic_context_charge_steps(context, examined + (path->helper_depth == 0 ? 1 : path->step_cost[0]));
        if (*status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(sxml_atomic_item_from_integer(count));
        }
        return true;
    }
    if (128 + (uint64_t)root.tree->node_count * 8 > remaining) {
        return false;
    }
    uint64_t examined;
    const sxml_axis_count_request request = {.origin = root, .name = step.name,
        .includes_self = step.axis == SXML_AXIS_ANCESTOR_OR_SELF || step.axis == SXML_AXIS_DESCENDANT_OR_SELF ||
                         step.axis == SXML_AXIS_PRECEDING_OR_SELF || step.axis == SXML_AXIS_FOLLOWING_OR_SELF ||
                         step.axis == SXML_AXIS_PRECEDING_SIBLING_OR_SELF ||
                         step.axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF,
        .matches_nodes = path->axis_count_matches_nodes};
    uint32_t count;
    if (step.axis == SXML_AXIS_ANCESTOR || step.axis == SXML_AXIS_ANCESTOR_OR_SELF) {
        count = sxml_arena_count_ancestors(request, &examined);
    } else if (step.axis == SXML_AXIS_DESCENDANT || step.axis == SXML_AXIS_DESCENDANT_OR_SELF) {
        count = sxml_arena_count_descendants(request, &examined);
    } else if (step.axis == SXML_AXIS_ATTRIBUTE) {
        count = sxml_arena_count_attributes(request, &examined);
    } else if (step.axis == SXML_AXIS_CHILD ||
               step.axis == SXML_AXIS_PRECEDING_SIBLING || step.axis == SXML_AXIS_PRECEDING_SIBLING_OR_SELF ||
               step.axis == SXML_AXIS_FOLLOWING_SIBLING || step.axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF) {
        count = sxml_arena_count_children_or_siblings(request, step.axis, &examined);
    } else {
        count = sxml_arena_count_document_order_axis(request, step.axis, &examined);
    }
    *status = sxml_dynamic_context_charge_steps(context, examined + (path->helper_depth == 0 ? 1 : path->step_cost[0]));
    if (*status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(sxml_atomic_item_from_integer(count));
    }
    return true;
}

static bool sxml_read_register_map(sxml_dynamic_context *context, sxml_ir_atom atom,
                                   sxml_item *item) {
    sxml_sequence map;
    if (!sxml_machine_peek_atom(context, atom, &map) ||
        map.content.representation != SXML_ITEM_REPRESENTATION_MAP_CELL ||
        map.content.type_or_node_index != SXML_TYPE_MAP) {
        return false;
    }
    *item = map.content;
    return true;
}

static bool sxml_read_register_text(sxml_dynamic_context *context,
                                    const sxml_register_plan *plan, sxml_sequence *result) {
    uint64_t remaining;
    sxml_node_reference node;
    if (!sxml_dynamic_context_plan_budget(context, &remaining) || remaining < 9 ||
        !sxml_read_register_root(context, plan->input_rows, &node)) {
        return false;
    }
    sxml_item value;
    if (plan->reduction == SXML_REGISTER_STRING_LENGTH) {
        size_t length;
        if (!sxml_arena_read_string_length(node, &length) || (uint64_t)length > INT64_MAX) {
            return false;
        }
        value = sxml_atomic_item_from_integer((int64_t)length);
    } else {
        bool contains;
        if (!sxml_arena_read_string_contains(node, plan->indexed_value, &contains)) {
            return false;
        }
        value = contains ? sxml_atomic_item_true() : sxml_atomic_item_false();
    }
    if (sxml_dynamic_context_charge_steps(context, 9) != SXML_STATUS_OK) {
        return false;
    }
    *result = sxml_sequence_from_item(value);
    return true;
}

static sxml_status sxml_deliver_register_result(sxml_dynamic_context *context,
    const sxml_register_plan *plan, size_t frame_base, sxml_sequence result) {
    if (plan->continuation.value == 0) {
        return sxml_machine_finish(context, result);
    }
    sxml_machine_bind(context,
        (sxml_slot_binding){.frame_base = frame_base, .slot = plan->result_slot}, result);
    sxml_machine_top(context)->expression = plan->continuation;
    return SXML_STATUS_OK;
}

static bool sxml_try_register_plan(sxml_dynamic_context *context,
                                   const sxml_register_plan *plan, sxml_status *status) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    if (task->phase != 0 || task->input_cursor != NULL ||
        task->output_cursor != NULL || task->item_demand != 0) {
        return false;
    }
    if (plan->reduction == SXML_REGISTER_STRING_LENGTH ||
        plan->reduction == SXML_REGISTER_STRING_CONTAINS) {
        sxml_sequence result;
        if (!sxml_read_register_text(context, plan, &result)) {
            return false;
        }
        *status = sxml_machine_finish(context, result);
        return true;
    }
    if (plan->reduction == SXML_REGISTER_SUM || plan->reduction == SXML_REGISTER_DISTINCT ||
        plan->reduction == SXML_REGISTER_APPEND_MAP ||
        plan->cardinality_source != SXML_REGISTER_CARDINALITY_NONE) {
        sxml_sequence result;
        bool handled;
        if (plan->reduction == SXML_REGISTER_SUM) {
            sxml_register_integer_inputs inputs = {0};
            const bool has_input = plan->path.count == 0
                ? sxml_machine_peek_atom(context, plan->input_rows, &inputs.values)
                : sxml_read_register_root(context, plan->path.input, &inputs.root);
            if (!has_input) {
                return false;
            }
            if (plan->scalar_body.value != 0) {
                *status = sxml_evaluate_scalar_loop(context, task->function,
                    &(sxml_scalar_loop_request){.operation = SXML_SCALAR_LOOP_SUM, .input = inputs.values,
                        .focus = plan->scalar_focus, .body = plan->scalar_body},
                    sxml_machine_peek_atom, &result, &handled);
            } else {
                if (plan->integer_operand.atom_kind != SXML_IR_ATOM_KIND_NONE) {
                    sxml_sequence operand;
                    if (!sxml_machine_peek_atom(context, plan->integer_operand, &operand) ||
                        operand.content.representation != SXML_ITEM_REPRESENTATION_INTEGER) {
                        return false;
                    }
                    inputs.operand = operand.content.payload.integer;
                }
                *status = sxml_register_integer_plan_run(context, plan, &inputs, &handled, &result);
            }
        } else if (plan->reduction == SXML_REGISTER_DISTINCT) {
            sxml_register_distinct_inputs inputs = {0};
            sxml_sequence array;
            if (!sxml_machine_peek_atom(context, plan->input_rows, &inputs.indexes) ||
                !sxml_machine_peek_atom(context, plan->indexed_array, &array) ||
                array.content.representation != SXML_ITEM_REPRESENTATION_ARRAY_CELL) {
                return false;
            }
            inputs.array = array.content;
            if (plan->membership_map.atom_kind != SXML_IR_ATOM_KIND_NONE &&
                !sxml_read_register_map(context, plan->membership_map, &inputs.membership)) {
                return false;
            }
            *status = sxml_register_distinct_plan_run(context, plan, &inputs, &handled, &result);
        } else if (plan->reduction == SXML_REGISTER_APPEND_MAP) {
            sxml_register_append_inputs inputs = {
                .value = sxml_sequence_from_item(sxml_atomic_item_true())};
            if (!sxml_machine_peek_atom(context, plan->input_rows, &inputs.keys) ||
                !sxml_read_register_map(context, plan->base_map, &inputs.base) ||
                (plan->entry_value.atom_kind != SXML_IR_ATOM_KIND_NONE &&
                 !sxml_machine_peek_atom(context, plan->entry_value, &inputs.value))) {
                return false;
            }
            const size_t depth = context->task_stack.task_count;
            if (plan->may_consume_base && depth >= 2 && !task->delivers_content) {
                const sxml_evaluator_task *frame = &context->task_stack.tasks[depth - 2];
                if (frame->task_kind == SXML_EVALUATOR_TASK_KIND_RETURN &&
                    frame->function == task->function && frame->frame_base == task->frame_base) {
                    inputs.movable_base = &context->frame_stack.slots[
                        task->frame_base + plan->base_map.slot.value - 1].value;
                }
            }
            *status = sxml_register_append_plan_run(context, &inputs, &handled, &result);
        } else {
            sxml_item item;
            const bool wildcard = plan->cardinality_source == SXML_REGISTER_CARDINALITY_LOOKUP_ITEMS;
            if (plan->cardinality_source == SXML_REGISTER_CARDINALITY_ARRAY_ITEMS || wildcard) {
                sxml_sequence collection;
                if (!sxml_machine_peek_atom(context, plan->input_rows, &collection) ||
                    (collection.content.representation != SXML_ITEM_REPRESENTATION_ARRAY_CELL &&
                     !(wildcard && collection.content.representation == SXML_ITEM_REPRESENTATION_MAP_CELL &&
                       collection.content.type_or_node_index == SXML_TYPE_MAP))) {
                    return false;
                }
                item = collection.content;
            } else if (!sxml_read_register_map(context, plan->input_rows, &item)) {
                return false;
            }
            *status = sxml_register_cardinality_plan_run(context, plan, item, &handled, &result);
        }
        if (*status == SXML_STATUS_OK && handled) {
            *status = sxml_deliver_register_result(context, plan, task->frame_base, result);
        }
        return handled || *status != SXML_STATUS_OK;
    }
    sxml_node_reference root;
    if (!sxml_read_register_root(context, plan->path.input, &root)) {
        return false;
    }
    if (plan->reduction == SXML_REGISTER_CHILD_COUNT_REPORT ||
        plan->reduction == SXML_REGISTER_FILTERED_PREFIX) {
        sxml_sequence result;
        bool handled;
        *status = plan->reduction == SXML_REGISTER_CHILD_COUNT_REPORT
            ? sxml_register_child_count_report_run(context, plan, root, &handled, &result)
            : sxml_register_filtered_prefix_run(context, plan, root, &handled, &result);
        if (handled && *status == SXML_STATUS_OK) {
            *status = sxml_machine_finish(context, result);
        }
        return handled || *status != SXML_STATUS_OK;
    }
    sxml_sequence rows = sxml_sequence_empty();
    if (plan->input_rows.atom_kind != SXML_IR_ATOM_KIND_NONE &&
        !sxml_machine_peek_atom(context, plan->input_rows, &rows)) {
        return false;
    }
    sxml_sequence result;
    bool handled;
    *status = sxml_register_plan_run(context, plan, root, rows, &handled, &result);
    if (*status == SXML_STATUS_OK && handled) {
        *status = sxml_deliver_register_result(context, plan, task->frame_base, result);
    }
    return handled || *status != SXML_STATUS_OK;
}

static sxml_status sxml_deliver_path_result(sxml_dynamic_context *context, const sxml_forward_path *path,
                                            sxml_sequence result) {
    if (path->continuation.value == 0) {
        return sxml_machine_finish(context, result);
    }
    sxml_evaluator_task *task = sxml_machine_top(context);
    sxml_machine_bind(context,
        (sxml_slot_binding){.frame_base = task->frame_base, .slot = path->result_slot}, result);
    task->expression = path->continuation;
    return SXML_STATUS_OK;
}

/* Only singleton completed XML trees qualify. If the original work does
   not fit the step budget, let ordinary IR identify the failing instruction. */
static bool sxml_try_forward_path(sxml_dynamic_context *context,
                                  const sxml_ir_expression *expression, sxml_status *status) {
    const sxml_forward_path *path = expression->forward_path;
    const sxml_evaluator_task *task = sxml_machine_top(context);
    if (path == NULL || task->phase != 0 ||
        task->delivers_content || task->input_cursor != NULL || task->output_cursor != NULL ||
        task->item_demand != 0) {
        return false;
    }
    if (path->has_axis_count) {
        sxml_sequence count;
        const bool handled = sxml_read_axis_count(context, path, &count, status);
        if (handled && *status == SXML_STATUS_OK) {
            *status = sxml_deliver_path_result(context, path, count);
        }
        return handled;
    }
    if (!sxml_fits_helper_frames(context, path)) {
        return false;
    }
    sxml_node_reference root;
    if (!sxml_read_register_root(context, path->input, &root)) {
        return false;
    }
    uint64_t remaining;
    if ((path->selects_last || path->reduction != SXML_PATH_REDUCTION_NONE || path->helper_depth != 0) &&
        (!sxml_dynamic_context_plan_budget(context, &remaining) ||
         context->maximum_evaluation_depth != SXML_EVALUATOR_DEFAULT_MAXIMUM_EVALUATION_DEPTH ||
         128 + (uint64_t)root.tree->node_count * 8 > remaining)) {
        return false;
    }
    sxml_sequence result;
    uint64_t step_count;
    *status = sxml_evaluator_run_forward_path(context, path, root, &result, &step_count);
    if (*status != SXML_STATUS_OK) {
        return true;
    }
    step_count -= 1; /* The machine already charged the current expression. */
    if (context->maximum_evaluation_step_count != 0 &&
        step_count > context->maximum_evaluation_step_count - context->evaluation_step_count) {
        sxml_sequence_release(result);
        return false;
    }
    *status = sxml_dynamic_context_charge_steps(context, step_count);
    if (*status == SXML_STATUS_OK) {
        *status = sxml_deliver_path_result(context, path, result);
    } else {
        sxml_sequence_release(result);
    }
    return true;
}

static bool sxml_try_attribute_lookup(sxml_dynamic_context *context,
                                      const sxml_ir_expression *expression, sxml_status *status) {
    const sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_ir_attribute_lookup *plan = expression->attribute_lookup;
    if (task->phase != 0 || task->delivers_content || task->input_cursor != NULL ||
        task->output_cursor != NULL || task->item_demand != 0) {
        return false;
    }
    sxml_sequence input;
    sxml_sequence probe;
    sxml_node_reference parent;
    if (!sxml_machine_peek_atom(context, plan->input, &input) ||
        input.content.representation != SXML_ITEM_REPRESENTATION_NODE ||
        sxml_item_get_node(input.content, &parent) != SXML_STATUS_OK ||
        !parent.tree->is_completed_arena ||
        !sxml_machine_peek_atom(context, plan->probe, &probe)) {
        return false;
    }
    const sxml_ir_static_context *comparison =
        sxml_module_static_context(task->function->unit, plan->comparison_module);
    const sxml_byte_view collation_uri = comparison == NULL
        ? (sxml_byte_view){0} : comparison->default_collation_uri;
    if (comparison == NULL || collation_uri.byte_count != 0) {
        sxml_collation collation;
        const sxml_function_call call = {
            .dynamic_context = context, .item_heap = context->item_heap, .error_record = NULL};
        if (sxml_function_library_find_collation(&call, collation_uri, &collation) != SXML_STATUS_OK ||
            !sxml_collation_is_codepoint_order(&collation)) {
            return false;
        }
    }
    sxml_sequence result;
    if (sxml_sequence_get_representation(probe) != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        if (plan->selects_descendants || parent.namespace_number != 0) {
            return false;
        }
        bool handled;
        *status = sxml_evaluator_match_attribute_strings(context,
            &(sxml_arena_attribute_lookup){.parent = parent, .element_name = plan->element_name,
                .attribute_name = plan->attribute_name}, probe, &handled, &result);
        if (handled && *status == SXML_STATUS_OK) {
            *status = sxml_machine_finish(context, result);
        }
        return handled || *status != SXML_STATUS_OK;
    }
    sxml_atomic_datum datum;
    if (!sxml_item_is_atomic(probe.content) ||
        sxml_atomic_item_get_primitive_type(probe.content).index != SXML_TYPE_XS_STRING ||
        sxml_atomic_item_get_datum(probe.content, &datum) != SXML_STATUS_OK) {
        return false;
    }
    sxml_arena_attribute_matches matches;
    if (!sxml_arena_tree_lookup_attribute(
            &(sxml_arena_attribute_lookup){.parent = parent, .element_name = plan->element_name,
                .attribute_name = plan->attribute_name, .value = datum.datum_details.string.utf8,
                .selects_descendants = plan->selects_descendants}, &matches)) {
        return false;
    }
    *status = sxml_evaluator_read_index_matches(context, &matches, &result);
    if (*status == SXML_STATUS_OK) {
        *status = sxml_machine_finish(context, result);
    }
    return true;
}

/* A transition in the same expression task still counts as one turn.
   Leave limit reporting and error cleanup to the outer dispatch. */
static bool sxml_machine_charge_inline_step(sxml_dynamic_context *context) {
    const uint64_t maximum = context->maximum_evaluation_step_count;
    if (maximum == 0) {
        return true;
    }
    if (context->evaluation_step_count >= maximum) {
        return false;
    }
    context->evaluation_step_count += 1;
    return true;
}

typedef struct sxml_frame_run {
    sxml_status status;
    bool advances;
    bool yields;
} sxml_frame_run;

static sxml_status sxml_branch_on_register(sxml_dynamic_context *context,
                                          const sxml_ir_conditional *conditional) {
    sxml_sequence condition;
    sxml_status status = sxml_machine_read_atom(context, conditional->condition, &condition);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_effective_boolean_value truth;
    if (condition.content.representation == SXML_ITEM_REPRESENTATION_BOOLEAN) {
        truth.is_true = condition.content.payload.integer != 0;
    } else {
        status = sxml_evaluator_compute_effective_boolean_value(condition, context->error_record, &truth);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    sxml_machine_top(context)->expression = truth.is_true ? conditional->then_branch
                                                           : conditional->else_branch;
    return SXML_STATUS_OK;
}

/* Finish consecutive predecoded bindings in the current register frame.
   The untouched continuation can suspend, enter a physical plan, or
   deliver its result exactly as it would after an ordinary LET. */
static sxml_frame_run sxml_run_frame_registers(sxml_dynamic_context *context,
                                              const sxml_ir_expression *expression) {
    sxml_frame_run run = {0};
    sxml_evaluator_task *task = sxml_machine_top(context);
    const sxml_ir_unit *unit = task->function->unit;
    while (expression->frame_opcode != SXML_FRAME_ORDINARY &&
           expression->register_plan == NULL && expression->forward_path == NULL &&
           expression->attribute_lookup == NULL && expression->deferred_input.value == 0) {
        if (expression->frame_opcode == SXML_FRAME_BRANCH) {
            const sxml_status status = sxml_branch_on_register(context, &expression->conditional);
            if (status != SXML_STATUS_OK) {
                return (sxml_frame_run){.status = status};
            }
            if (!sxml_machine_charge_inline_step(context)) {
                return (sxml_frame_run){.yields = true};
            }
            task = sxml_machine_top(context);
            expression = sxml_ir_unit_get_expression(unit, task->expression);
            run.advances = true;
            continue;
        }
        const sxml_ir_let *binding = &expression->let;
        const sxml_ir_expression_index index = binding->bound_expression;
        const sxml_ir_expression *operand = sxml_ir_unit_get_expression(unit, index);
        const sxml_frame_opcode opcode = (sxml_frame_opcode)expression->frame_opcode;
        sxml_sequence origin;
        if (opcode == SXML_FRAME_AXIS) {
            const uint64_t maximum = context->maximum_evaluation_step_count;
            if ((maximum != 0 && maximum - context->evaluation_step_count < 3) ||
                !sxml_machine_peek_atom(context, operand->map.input, &origin) ||
                origin.content.representation != SXML_ITEM_REPRESENTATION_NODE) {
                break;
            }
            if (maximum != 0) {
                context->evaluation_step_count += 3;
            }
        } else if (!sxml_machine_charge_inline_step(context)) {
            break;
        }
        sxml_sequence value;
        sxml_status status;
        if (opcode == SXML_FRAME_NATIVE) {
            const sxml_ir_expression_index previous = task->expression;
            task->expression = index;
            status = sxml_static_leaf_value(context, &operand->static_call, &value);
            task = sxml_machine_top(context);
            task->expression = previous;
        } else if (opcode == SXML_FRAME_AXIS) {
            status = sxml_axis_value(context, sxml_ir_unit_get_expression(unit, operand->map.body), origin, &value);
        } else {
            status = sxml_make_leaf_value(context, operand, &value);
        }
        task = sxml_machine_top(context);
        if (status != SXML_STATUS_OK) {
            task->phase = 1;
            const sxml_evaluator_task bound = sxml_expression_task(task->function, task->frame_base, index);
            const sxml_status pushed = sxml_machine_push(context, &bound);
            return (sxml_frame_run){.status = pushed == SXML_STATUS_OK ? status : pushed};
        }
        if (context->has_task_value) {
            sxml_sequence_release(sxml_machine_take_value(context));
        }
        if (!sxml_machine_charge_inline_step(context)) {
            task->phase = 1;
            context->task_value = value;
            context->has_task_value = true;
            return (sxml_frame_run){.yields = true};
        }
        sxml_machine_bind(context,
            (sxml_slot_binding){.frame_base = task->frame_base, .slot = binding->variable}, value);
        task->expression = binding->body;
        if (!sxml_machine_charge_inline_step(context)) {
            return (sxml_frame_run){.yields = true};
        }
        run.advances = true;
        expression = sxml_ir_unit_get_expression(unit, task->expression);
    }
    return run;
}

static bool sxml_machine_dispatch_element(sxml_dynamic_context *context,
                                          const sxml_ir_named_dispatch *dispatch,
                                          sxml_ir_expression_index *branch) {
    uint64_t remaining;
    sxml_sequence input;
    sxml_node_reference node;
    sxml_node_description description;
    if (!sxml_dynamic_context_plan_budget(context, &remaining) || remaining < 8 ||
        !sxml_machine_peek_atom(context, dispatch->input, &input) ||
        input.content.representation != SXML_ITEM_REPRESENTATION_NODE ||
        sxml_item_get_node(input.content, &node) != SXML_STATUS_OK ||
        !node.tree->is_completed_arena || node.namespace_number != 0 ||
        sxml_node_describe(node, &description) != SXML_STATUS_OK) {
        return false;
    }
    *branch = dispatch->default_branch;
    if (description.node_kind == SXML_NODE_KIND_ELEMENT) {
        const uint32_t name = description.node_name.index;
        size_t first = 0;
        size_t last = dispatch->case_count;
        while (first < last) {
            const size_t middle = first + (last - first) / 2;
            const sxml_ir_named_case *entry = &dispatch->cases[middle];
            if (entry->name.index == name) {
                *branch = entry->branch;
                break;
            }
            if (entry->name.index < name) {
                first = middle + 1;
            } else {
                last = middle;
            }
        }
    }
    context->evaluation_step_count += 7;
    return true;
}

/* Follow frame-local continuations until the expression suspends or finishes. */
static sxml_status sxml_machine_step_expression(sxml_dynamic_context *context) {
    for (;;) {
        sxml_evaluator_task *task = sxml_machine_top(context);
        const sxml_ir_expression *expression =
            sxml_ir_unit_get_expression(task->function->unit, task->expression);
        sxml_status path_status;
        const sxml_register_plan *plan = expression->register_plan;
        if (plan != NULL && task->expression.value == plan->entry.value &&
            sxml_try_register_plan(context, plan, &path_status)) {
            return path_status;
        }
        if (expression->attribute_lookup != NULL && sxml_try_attribute_lookup(context, expression, &path_status)) {
            return path_status;
        }
        if (expression->forward_path != NULL && sxml_try_forward_path(context, expression, &path_status)) {
            return path_status;
        }
        if (expression->deferred_input.value != 0) {
            sxml_deferred_input_step step = {.is_handled = false};
            const sxml_status status = sxml_machine_read_deferred_input(context, expression, &step);
            if (status != SXML_STATUS_OK || step.is_handled) {
                return status;
            }
        }
        switch (expression->expression_kind) {
        case SXML_IR_EXPRESSION_KIND_LET: {
            if (expression->frame_opcode != SXML_FRAME_ORDINARY && task->phase == 0 &&
                !task->delivers_content && task->item_demand == 0) {
                const sxml_frame_run run = sxml_run_frame_registers(context, expression);
                if (run.status != SXML_STATUS_OK || run.yields) {
                    return run.status;
                }
                if (run.advances) {
                    continue;
                }
            }
            sxml_sequence value;
            if (task->phase == 0) {
                if (expression->let.named_dispatch != NULL &&
                    sxml_machine_dispatch_element(context, expression->let.named_dispatch, &task->expression)) {
                    break;
                }
                if (expression->let.is_deferred) {
                    sxml_machine_defer_binding(context, &expression->let);
                    task->expression = expression->let.body;
                    break;
                }
                if (expression->let.returns_bound_value) {
                    /* A binding returned unchanged runs in tail position.
                       It can deliver directly into a constructor (D166). */
                    task->expression = expression->let.bound_expression;
                    break;
                }
                task->phase = 1;
                /* A content LET's value goes into the construction (D166). */
                const bool delivers_content = task->delivers_content && expression->let.is_content;
                const sxml_ir_expression *operand = sxml_ir_unit_get_expression(
                    task->function->unit, expression->let.bound_expression);
                if (!delivers_content && sxml_expression_kind_is_leaf(operand->expression_kind) &&
                    sxml_machine_charge_inline_step(context)) {
                    const sxml_status status = sxml_make_leaf_value(context, operand, &value);
                    if (status != SXML_STATUS_OK) {
                        /* Preserve the operand as the source of its error. */
                        const sxml_evaluator_task bound = sxml_expression_task(
                            task->function, task->frame_base, expression->let.bound_expression);
                        const sxml_status pushed = sxml_machine_push(context, &bound);
                        return pushed == SXML_STATUS_OK ? status : pushed;
                    }
                    if (context->has_task_value) {
                        sxml_sequence_release(sxml_machine_take_value(context));
                    }
                    if (!sxml_machine_charge_inline_step(context)) {
                        context->task_value = value;
                        context->has_task_value = true;
                        return SXML_STATUS_OK;
                    }
                } else {
                    sxml_evaluator_task bound = sxml_expression_task(
                        task->function, task->frame_base, expression->let.bound_expression);
                    bound.delivers_content = delivers_content;
                    const size_t task_count = context->task_stack.task_count;
                    const sxml_status status = sxml_machine_push_operand(context, &bound);
                    if (status != SXML_STATUS_OK || context->task_stack.task_count != task_count ||
                        !context->has_task_value) {
                        return status;
                    }
                    /* An in-place operand finished without a task of its own.
                       Take its value here, charging the LET's usual resume. */
                    if (!sxml_machine_charge_inline_step(context)) {
                        return SXML_STATUS_OK;
                    }
                    value = sxml_machine_take_value(context);
                }
                task = sxml_machine_top(context);
            } else {
                value = sxml_machine_take_value(context);
            }
            /* The body replaces the LET: no task waits for it (tail). */
            sxml_machine_bind(context,
                              (sxml_slot_binding){.frame_base = task->frame_base,
                                                  .slot = expression->let.variable},
                              value);
            task->expression = expression->let.body;
            task->phase = 0;
            break;
        }
        case SXML_IR_EXPRESSION_KIND_CONDITIONAL: {
            /* XPath 4.0, section 4.14: the effective boolean value chooses;
               the branch replaces the conditional (tail). */
            const sxml_status status = sxml_branch_on_register(context, &expression->conditional);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            break;
        }
        case SXML_IR_EXPRESSION_KIND_STATIC_CALL:
            return sxml_start_static_call(context, &expression->static_call);
        case SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL:
            return sxml_start_dynamic_call(context, &expression->dynamic_call);
        case SXML_IR_EXPRESSION_KIND_GLOBAL_READ:
            return sxml_machine_step_global_read(context, &expression->global_read);
        case SXML_IR_EXPRESSION_KIND_MAP:
            return sxml_machine_step_map(context, &expression->map);
        case SXML_IR_EXPRESSION_KIND_FILTER:
            return sxml_machine_step_filter(context, &expression->filter);
        case SXML_IR_EXPRESSION_KIND_QUANTIFIED:
            return sxml_machine_step_quantified(context, &expression->quantified);
        case SXML_IR_EXPRESSION_KIND_SORT:
            return sxml_machine_step_sort(context, &expression->sort);
        case SXML_IR_EXPRESSION_KIND_TRY_CATCH:
        case SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_ATTRIBUTE_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_NAMESPACE_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_COMMENT_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_SHALLOW_COPY:
        case SXML_IR_EXPRESSION_KIND_APPLY_TEMPLATES:
        case SXML_IR_EXPRESSION_KIND_STREAM:
        case SXML_IR_EXPRESSION_KIND_MERGE:
            /* Evaluated by evaluator parts (XQuery and XSLT, D101). */
            return sxml_machine_start_part_kind(context, expression->expression_kind);
        case SXML_IR_EXPRESSION_KIND_NONE:
        case SXML_IR_EXPRESSION_KIND_ATOM:
        case SXML_IR_EXPRESSION_KIND_SEQUENCE:
        case SXML_IR_EXPRESSION_KIND_BINARY:
        case SXML_IR_EXPRESSION_KIND_UNARY:
        case SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION:
        case SXML_IR_EXPRESSION_KIND_FUNCTION_REFERENCE:
        case SXML_IR_EXPRESSION_KIND_LOOKUP:
        case SXML_IR_EXPRESSION_KIND_STEP:
        case SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER:
        case SXML_IR_EXPRESSION_KIND_CAST:
        case SXML_IR_EXPRESSION_KIND_CASTABLE:
        case SXML_IR_EXPRESSION_KIND_INSTANCE_OF:
        case SXML_IR_EXPRESSION_KIND_TREAT:
        case SXML_IR_EXPRESSION_KIND_COERCE:
        case SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR:
        case SXML_IR_EXPRESSION_KIND_RAISE:
        case SXML_IR_EXPRESSION_KIND_COUNT: {
            sxml_sequence value = sxml_sequence_empty();
            const sxml_status status = sxml_make_leaf_value(context, expression, &value);
            return status == SXML_STATUS_OK ? sxml_machine_finish(context, value) : status;
        }
        }
        if (!sxml_machine_charge_inline_step(context)) {
            return SXML_STATUS_OK;
        }
    }
}

/* Uses the nearest expression with a source span. Generated code
   lacks a span, so its errors point to the surrounding expression. */
static void sxml_machine_locate_error(sxml_dynamic_context *context,
                                      sxml_status status) {
    sxml_error_record *record = context->error_record;
    if (record == NULL || !sxml_status_has_error_record(status) ||
        record->diagnostic.location.line_number != 0) {
        return;
    }
    const sxml_evaluator_task_stack *stack = &context->task_stack;
    for (size_t task_count = stack->task_count; task_count != 0; task_count -= 1) {
        const sxml_evaluator_task *task = &stack->tasks[task_count - 1];
        if (task->function == NULL || task->expression.value == 0) {
            continue;
        }
        const sxml_ir_unit *unit = task->function->unit;
        const sxml_ir_source_span span =
            sxml_ir_unit_get_expression(unit, task->expression)->source_span;
        if (span.line_number == 0) {
            continue;
        }
        const uint32_t module_number = sxml_task_module_number(task);
        record->diagnostic.location = (sxml_source_location){
            .source_name = module_number != 0 && module_number < unit->module_count
                               ? unit->modules[module_number].source_name
                               : unit->source_name,
            .line_number = span.line_number,
            .column_number = span.column_number,
            .byte_offset = span.byte_offset};
        break;
    }
}

/* An error raised by the top task of a machine loop with base base_count. */
typedef struct sxml_caught_error {
    size_t base_count;
    sxml_status status;
} sxml_caught_error;

/* Hands error to the innermost catching task below the top task and above
   the loop's base (src/evaluator_machine_internal.h, "Catching"; XQuery
   4.0, "Try/Catch Expressions"): releases the tasks above it, clears its mark and
   stores the status. Returns false, changing nothing, when the status is
   not a dynamic or type error or no task catches it. */
static bool sxml_machine_catch(sxml_dynamic_context *context, sxml_caught_error error) {
    if (error.status != SXML_STATUS_DYNAMIC_ERROR &&
        error.status != SXML_STATUS_TYPE_ERROR) {
        return false;
    }
    const size_t task_count = context->task_stack.task_count;
    /* The top task's own failure is never handed to itself. A task with
       stops_catching (a global's computation, D234) hides its failures
       from the catching tasks of its unit below it, not from those of
       the unit evaluation that asked for its unit (fn:load-xquery-module,
       fn:transform). */
    size_t catching_count = task_count > 0 ? task_count - 1 : 0;
    const sxml_ir_unit *hidden_unit =
        task_count > 0 && context->task_stack.tasks[task_count - 1].stops_catching
            ? context->task_stack.tasks[task_count - 1].function->unit
            : NULL;
    while (catching_count > error.base_count) {
        const sxml_evaluator_task *below = &context->task_stack.tasks[catching_count - 1];
        if (below->catches_errors &&
            (hidden_unit == NULL || below->function == NULL ||
             below->function->unit != hidden_unit)) {
            break;
        }
        if (below->stops_catching && below->function != NULL) {
            hidden_unit = below->function->unit;
        }
        catching_count -= 1;
    }
    if (catching_count <= error.base_count) {
        return false;
    }
    sxml_machine_unwind(context, catching_count);
    sxml_machine_top(context)->catches_errors = false;
    context->caught_status = error.status;
    return true;
}

/* Runs tasks until the stack is back at base_count; the value of the last
   one is left in the context's task value. */
static sxml_status sxml_machine_run(sxml_dynamic_context *context, size_t base_count) {
    while (context->task_stack.task_count > base_count) {
        /* One step per task run (D89), so no evaluation runs unbounded. */
        sxml_status status = sxml_dynamic_context_charge_steps(context, 1);
        if (status != SXML_STATUS_OK) {
            /* A caught error its catching task has not read yet goes with
               the tasks: the limit is reported with its own description
               alone. */
            if (context->caught_status != SXML_STATUS_OK && context->error_record != NULL) {
                const sxml_byte_view description =
                    context->error_record->diagnostic.description;
                sxml_evaluator_machine_forget_caught_error(context);
                context->error_record->diagnostic.description = description;
            }
            sxml_machine_unwind(context, base_count);
            return status;
        }
        switch (sxml_machine_top(context)->task_kind) {
        case SXML_EVALUATOR_TASK_KIND_EXPRESSION:
            status = sxml_machine_step_expression(context);
            break;
        case SXML_EVALUATOR_TASK_KIND_CALL:
            status = sxml_machine_step_call(context);
            break;
        case SXML_EVALUATOR_TASK_KIND_RETURN:
            status = sxml_machine_finish(context, sxml_machine_take_value(context));
            break;
        case SXML_EVALUATOR_TASK_KIND_NATIVE_STEP:
            status = sxml_machine_step_native(context);
            break;
        case SXML_EVALUATOR_TASK_KIND_COERCE_RESULT:
            status = sxml_machine_step_coerce_result(context);
            break;
        case SXML_EVALUATOR_TASK_KIND_PART: {
            sxml_evaluator_task *task = sxml_machine_top(context);
            status = task->details.part.step(context, task);
            break;
        }
        }
        if (status != SXML_STATUS_OK) {
            sxml_machine_locate_error(context, status);
            if (sxml_machine_catch(context,
                                   (sxml_caught_error){.base_count = base_count,
                                                       .status = status})) {
                continue;
            }
            sxml_machine_unwind(context, base_count);
            return status;
        }
    }
    return SXML_STATUS_OK;
}

/* ---------------------------------------------------------- Machine API */

sxml_evaluator_part_step_function sxml_evaluator_find_kind_handler(
    const sxml_evaluator_registered_part_view *parts, sxml_ir_expression_kind kind) {
    sxml_evaluator_part_step_function found = NULL;
    for (size_t part_index = 0; part_index < parts->part_count; part_index += 1) {
        const sxml_evaluator_part *part = parts->parts[part_index].part;
        for (size_t handler_index = 0; handler_index < part->kind_handler_count;
             handler_index += 1) {
            const sxml_evaluator_kind_handler *handler = &part->kind_handlers[handler_index];
            if (handler->expression_kind != kind) {
                continue;
            }
            if (found != NULL || handler->step == NULL) {
                /* Claimed twice: no part evaluates it (D101). */
                return NULL;
            }
            found = handler->step;
        }
    }
    return found;
}

sxml_evaluator_task *sxml_evaluator_machine_top(sxml_dynamic_context *dynamic_context) {
    return sxml_machine_top(dynamic_context);
}

sxml_status sxml_evaluator_machine_push_expression(
    sxml_dynamic_context *dynamic_context, sxml_ir_expression_index expression) {
    const sxml_evaluator_task *top = sxml_machine_top(dynamic_context);
    const sxml_evaluator_task task =
        sxml_expression_task(top->function, top->frame_base, expression);
    return sxml_machine_push(dynamic_context, &task);
}

sxml_status sxml_evaluator_machine_push_content(sxml_dynamic_context *dynamic_context,
                                                sxml_ir_expression_index expression) {
    const sxml_evaluator_task *top = sxml_machine_top(dynamic_context);
    sxml_evaluator_task task = sxml_expression_task(top->function, top->frame_base, expression);
    task.delivers_content = true;
    return sxml_machine_push(dynamic_context, &task);
}

void *sxml_evaluator_machine_find_receiver(sxml_dynamic_context *dynamic_context) {
    const size_t top_index = dynamic_context->task_stack.task_count - 1;
    if (!dynamic_context->task_stack.tasks[top_index].delivers_content) {
        return NULL;
    }
    sxml_evaluator_part_task_state *receiver =
        sxml_machine_find_receiver(dynamic_context, top_index);
    return receiver != NULL ? receiver->state : NULL;
}

sxml_status sxml_evaluator_machine_deliver(sxml_dynamic_context *dynamic_context,
                                           sxml_sequence value) {
    const size_t top_index = dynamic_context->task_stack.task_count - 1;
    if (!dynamic_context->task_stack.tasks[top_index].delivers_content) {
        sxml_sequence_release(value);
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return sxml_machine_deliver(dynamic_context, top_index, value);
}

sxml_status sxml_evaluator_machine_push_part_task(
    sxml_dynamic_context *dynamic_context,
    const sxml_evaluator_part_task_state *part_state) {
    const sxml_evaluator_task *top = sxml_machine_top(dynamic_context);
    sxml_evaluator_task task =
        sxml_expression_task(top->function, top->frame_base, top->expression);
    task.task_kind = SXML_EVALUATOR_TASK_KIND_PART;
    task.details.part = *part_state;
    const sxml_status status = sxml_machine_push(dynamic_context, &task);
    if (status != SXML_STATUS_OK) {
        sxml_machine_release_task(dynamic_context, &task);
    }
    return status;
}

sxml_status sxml_evaluator_machine_finish(sxml_dynamic_context *dynamic_context,
                                          sxml_sequence value) {
    return sxml_machine_finish(dynamic_context, value);
}

sxml_sequence sxml_evaluator_machine_take_value(sxml_dynamic_context *dynamic_context) {
    return sxml_machine_take_value(dynamic_context);
}

sxml_status sxml_evaluator_machine_take_caught_status(
    sxml_dynamic_context *dynamic_context) {
    const sxml_status status = dynamic_context->caught_status;
    dynamic_context->caught_status = SXML_STATUS_OK;
    return status;
}

void sxml_evaluator_machine_forget_caught_error(sxml_dynamic_context *dynamic_context) {
    if (dynamic_context->error_record != NULL) {
        *dynamic_context->error_record = (sxml_error_record){.value = NULL};
    }
}

sxml_status sxml_evaluator_machine_read_atom(sxml_dynamic_context *dynamic_context,
                                             sxml_ir_atom atom, sxml_sequence *value) {
    return sxml_machine_read_atom(dynamic_context, atom, value);
}

void sxml_evaluator_machine_bind_slot(sxml_dynamic_context *dynamic_context,
                                      sxml_ir_slot slot, sxml_sequence value) {
    const size_t frame_base = sxml_machine_top(dynamic_context)->frame_base;
    sxml_machine_bind(dynamic_context,
                      (sxml_slot_binding){.frame_base = frame_base, .slot = slot}, value);
}

sxml_status sxml_evaluator_machine_raise(sxml_dynamic_context *dynamic_context,
                                         const sxml_static_error *error) {
    return sxml_error_record_report(dynamic_context->error_record, error);
}

sxml_status sxml_evaluator_machine_test_predicate(sxml_dynamic_context *dynamic_context,
                                                  const sxml_predicate_value *predicate,
                                                  bool *selects) {
    sxml_predicate_outcome outcome = {.selects = false};
    const sxml_status status = sxml_predicate_selects(
        dynamic_context,
        (sxml_predicate_test){.value = predicate->value, .position = predicate->position},
        &outcome);
    if (status == SXML_STATUS_OK) {
        *selects = outcome.selects;
    }
    return status;
}

/* ---------------------------------------------------------- Entry points */

/* Reads a value completely, so lazy sequences in it raise now (D51). */
static sxml_status sxml_value_make_complete(sxml_dynamic_context *context,
                                            sxml_sequence value) {
    uint64_t item_count = 0;
    return sxml_sequence_count(value, context->error_record, &item_count);
}

sxml_evaluator_global_table *sxml_evaluator_find_global_table(
    sxml_dynamic_context *dynamic_context, const sxml_ir_unit *unit) {
    for (size_t table_index = 0; table_index < dynamic_context->global_table_count;
         table_index += 1) {
        if (dynamic_context->global_tables[table_index].unit == unit) {
            return &dynamic_context->global_tables[table_index];
        }
    }
    return NULL;
}

/* Releases the global tables of the evaluation and their units. */
static void sxml_release_global_tables(sxml_dynamic_context *context) {
    sxml_sequence_release(context->update_implementation);
    context->update_implementation = sxml_sequence_empty();
    for (size_t table_index = 0; table_index < context->global_table_count;
         table_index += 1) {
        sxml_evaluator_global_table *table = &context->global_tables[table_index];
        for (size_t slot_index = 0; slot_index < table->slot_count; slot_index += 1) {
            sxml_sequence_release(table->slots[slot_index].value);
        }
        if (table->slots != NULL) {
            sxml_allocator_release(context->allocator, table->slots);
        }
        sxml_ir_unit_release(table->unit);
    }
    if (context->global_tables != NULL) {
        sxml_allocator_release(context->allocator, context->global_tables);
    }
    context->global_tables = NULL;
    context->global_table_count = 0;
    context->global_table_capacity = 0;
}

/* Makes room for one more global table. */
static sxml_status sxml_reserve_global_table(sxml_dynamic_context *context) {
    if (context->global_table_count < context->global_table_capacity) {
        return SXML_STATUS_OK;
    }
    const size_t capacity =
        context->global_table_capacity == 0 ? 2 : context->global_table_capacity * 2;
    size_t byte_count = 0;
    sxml_status status =
        sxml_size_multiply(capacity, sizeof(sxml_evaluator_global_table), &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = alignof(sxml_evaluator_global_table)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (context->global_table_count > 0) {
        memcpy(memory, context->global_tables,
               context->global_table_count * sizeof(sxml_evaluator_global_table));
        sxml_allocator_release(context->allocator, context->global_tables);
    }
    context->global_tables = memory;
    context->global_table_capacity = capacity;
    return SXML_STATUS_OK;
}

/* Adds a global table of unit with every slot ABSENT; writes its
   index. */
static sxml_status sxml_add_unbound_global_table(sxml_dynamic_context *context,
                                                 sxml_ir_unit *unit, size_t *table_index) {
    const size_t global_count =
        unit->global_variable_count > 1 ? unit->global_variable_count - 1 : 0;
    sxml_status status = sxml_reserve_global_table(context);
    void *memory = NULL;
    if (status == SXML_STATUS_OK && global_count > 0) {
        size_t byte_count = 0;
        status = sxml_size_multiply(global_count, sizeof(sxml_evaluator_slot), &byte_count);
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                context->allocator,
                (sxml_allocation_request){.byte_count = byte_count,
                                          .alignment = alignof(sxml_evaluator_slot)},
                &memory);
        }
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_ir_unit_retain(unit);
    *table_index = context->global_table_count;
    sxml_evaluator_global_table *table = &context->global_tables[context->global_table_count];
    *table = (sxml_evaluator_global_table){
        .unit = unit, .slots = memory, .slot_count = global_count, .extension = NULL};
    context->global_table_count += 1;
    for (size_t slot_index = 0; slot_index < global_count; slot_index += 1) {
        table->slots[slot_index] = (sxml_evaluator_slot){
            .value = sxml_sequence_empty(),
            .slot_state = SXML_EVALUATOR_SLOT_STATE_ABSENT};
    }
    return SXML_STATUS_OK;
}

/* Adds the global table of request->unit, filled from the request:
   external values coerced to their declared types (XPTY0004; XTTE0590
   for a stylesheet parameter, XSLT 4.0, 9.5), the others ABSENT; writes
   its index. */
static sxml_status sxml_add_global_table(sxml_dynamic_context *context,
                                         const sxml_evaluation_request *request,
                                         size_t *table_index) {
    sxml_ir_unit *unit = request->unit;
    const size_t global_count =
        unit->global_variable_count > 1 ? unit->global_variable_count - 1 : 0;
    if (global_count != 0 && request->global_values.slot_count != global_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = sxml_add_unbound_global_table(context, unit, table_index);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_evaluator_global_table *table = &context->global_tables[*table_index];
    for (size_t slot_index = 0; status == SXML_STATUS_OK && slot_index < global_count;
         slot_index += 1) {
        const sxml_ir_global_variable *variable = sxml_ir_unit_get_global_variable(
            unit, (sxml_ir_global_index){.value = (uint32_t)slot_index + 1});
        const sxml_evaluator_slot *given = &request->global_values.slots[slot_index];
        /* An ABSENT variable with an initializer is computed on first read
           (GLOBAL_READ, src/evaluator_global.c, D234); a given value
           wins over the initializer (XQuery 4.0, "Variable Declaration": an external
           variable's default). */
        if (given->slot_state != SXML_EVALUATOR_SLOT_STATE_BOUND) {
            continue;
        }
        sxml_sequence coerced = sxml_sequence_empty();
        status = sxml_evaluator_coerce(
            context,
            &(sxml_coercion_request){.value = given->value,
                                     .sequence_type = variable->declared_type,
                                     .role = variable->is_stylesheet_parameter
                                                 ? SXML_IR_COERCION_ROLE_TEMPLATE_PARAMETER
                                                 : SXML_IR_COERCION_ROLE_VARIABLE,
                                     .error_record = context->error_record},
            &coerced);
        if (status == SXML_STATUS_OK) {
            table->slots[slot_index] = (sxml_evaluator_slot){
                .value = coerced, .slot_state = SXML_EVALUATOR_SLOT_STATE_BOUND};
        }
    }
    return status;
}

/* Starts the main function: a RETURN owning its frame, with the focus
   slots bound to the context value (XPath 4.0, section 2.2.2), and its
   body. */
static sxml_status sxml_start_main_function(sxml_dynamic_context *context,
                                            const sxml_evaluation_request *request,
                                            size_t table_index) {
    const sxml_ir_function_index entry_index =
        request->entry_function.value != 0 ? request->entry_function
                                           : (sxml_ir_function_index){.value = 1};
    if (entry_index.value == 0 || entry_index.value >= request->unit->function_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_ir_function *main_function =
        sxml_ir_unit_get_function(request->unit, entry_index);
    if (main_function->body.value == 0) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    size_t frame_base = 0;
    sxml_status status =
        sxml_machine_push_frame(context, main_function->slot_count, &frame_base);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_evaluator_task main_return =
        sxml_expression_task(main_function, frame_base, main_function->body);
    main_return.task_kind = SXML_EVALUATOR_TASK_KIND_RETURN;
    main_return.counts_depth = true;
    status = sxml_machine_push(context, &main_return);
    if (status != SXML_STATUS_OK) {
        sxml_machine_pop_frame(context, frame_base);
        return status;
    }
    context->evaluation_depth += 1;
    if (request->has_context_value) {
        sxml_machine_bind_focus(
            context, &(sxml_focus_binding){.frame_base = frame_base,
                                           .focus = main_function->focus,
                                           .value = request->context_value,
                                           .position = 1,
                                           .size = 1});
    }
    const sxml_evaluator_task body =
        sxml_expression_task(main_function, frame_base, main_function->body);
    status = sxml_machine_push(context, &body);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    /* The context global; declared globals are computed on first read
       (src/evaluator_global.c, D101, D234). */
    return sxml_evaluator_bind_context_global(context, table_index);
}

/* Ends a run: restores the context for the next one. */
static void sxml_end_run(sxml_dynamic_context *context, size_t base_count) {
    sxml_machine_unwind(context, base_count);
    sxml_release_memo(context);
    context->is_running = false;
    context->error_record = NULL;
    context->caught_status = SXML_STATUS_OK;
}

sxml_status sxml_evaluator_evaluate(sxml_dynamic_context *dynamic_context,
                                    const sxml_evaluation_request *request,
                                    sxml_sequence *result) {
    if (dynamic_context->is_running || request->unit == NULL ||
        !request->unit->is_sealed) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_dynamic_context *context = dynamic_context;
    context->is_running = true;
    context->error_record = request->error_record;
    context->has_clock_reading = false;
    context->evaluation_step_count = 0;
    context->unit = request->unit;
    context->static_base_uri = request->static_base_uri;
    sxml_ir_unit_retain(request->unit);
    const size_t base_count = context->task_stack.task_count;
    size_t table_index = 0;
    sxml_status status = sxml_add_global_table(context, request, &table_index);
    if (status == SXML_STATUS_OK) {
        status = sxml_start_main_function(context, request, table_index);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_machine_run(context, base_count);
    }
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        value = sxml_machine_take_value(context);
        status = sxml_value_make_complete(context, value);
    }
    sxml_end_run(context, base_count);
    sxml_release_global_tables(context);
    context->unit = NULL;
    context->static_base_uri = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    sxml_ir_unit_release(request->unit);
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(value);
        return status;
    }
    *result = value;
    return SXML_STATUS_OK;
}

sxml_status sxml_evaluator_call_function_item(const sxml_function_call *call,
                                              sxml_sequence *result) {
    sxml_dynamic_context *context = call->dynamic_context;
    if (context == NULL || context->is_running ||
        !sxml_item_is_function_item(call->function_item)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const size_t argument_count = call->arguments.sequence_count;
    sxml_sequence *arguments = NULL;
    if (argument_count > 0) {
        void *memory = NULL;
        sxml_status status = sxml_allocator_allocate(
            context->allocator,
            (sxml_allocation_request){.byte_count = argument_count * sizeof(sxml_sequence),
                                      .alignment = alignof(sxml_sequence)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        arguments = memory;
        for (size_t argument_index = 0; argument_index < argument_count;
             argument_index += 1) {
            arguments[argument_index] = call->arguments.sequences[argument_index];
            sxml_sequence_retain(arguments[argument_index]);
        }
    }
    context->is_running = true;
    context->error_record = call->error_record;
    context->has_clock_reading = false;
    context->evaluation_step_count = 0;
    const size_t base_count = context->task_stack.task_count;
    sxml_evaluator_task root = sxml_expression_task(NULL, 0, (sxml_ir_expression_index){0});
    root.task_kind = SXML_EVALUATOR_TASK_KIND_CALL;
    sxml_item_retain(call->function_item);
    root.details.call = (sxml_call_state){.function_item = call->function_item,
                                          .callee = NULL,
                                          .native_function = NULL,
                                          .arguments = arguments,
                                          .argument_count = argument_count,
                                          .native_call = NULL};
    sxml_status status = sxml_machine_push(context, &root);
    if (status != SXML_STATUS_OK) {
        sxml_machine_release_task(context, &root);
    } else {
        status = sxml_machine_run(context, base_count);
    }
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        value = sxml_machine_take_value(context);
        status = sxml_value_make_complete(context, value);
    }
    sxml_end_run(context, base_count);
    /* The tables of units evaluated during the call (D154). */
    sxml_release_global_tables(context);
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(value);
        return status;
    }
    *result = value;
    return SXML_STATUS_OK;
}
