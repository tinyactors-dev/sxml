/*
 * Dense CSR graph representation and iterative graph algorithms (D338,
 * src/graph_internal.h).
 *
 * Every algorithm operates over dense uint32_t vertex indices with explicit
 * stacks allocated through sxml_allocator (no C recursion, D71) and charges
 * work to the caller's step meter.
 */
#include "graph_internal.h"

#include "memory_internal.h"
#include "xdm_internal.h"
#include "xdm_map_internal.h"

#include <stdalign.h>
#include <string.h>

enum {
    SXML_GRAPH_INITIAL_SLOT_COUNT = 16U,
    SXML_GRAPH_INITIAL_CAPACITY = 8U,
    SXML_GRAPH_STEP_BATCH = 64U,
};

/* ----------------------------------------------------- Allocation helpers */

static sxml_status graph_charge_steps(const sxml_graph *graph,
                                      uint64_t step_count) {
    if (graph->meter.operations == NULL ||
        graph->meter.operations->charge == NULL || step_count == 0) {
        return SXML_STATUS_OK;
    }
    return graph->meter.operations->charge(graph->meter.state, step_count);
}

typedef struct graph_array_spec {
    size_t element_count;
    size_t element_size;
    size_t alignment;
} graph_array_spec;

static sxml_status graph_allocate_array(sxml_allocator allocator,
                                        graph_array_spec spec,
                                        void **memory_out) {
    *memory_out = NULL;
    if (spec.element_count == 0) {
        return SXML_STATUS_OK;
    }
    if (spec.element_size != 0 &&
        spec.element_count > SIZE_MAX / spec.element_size) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    const size_t byte_count = spec.element_count * spec.element_size;
    return sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = byte_count,
                                  .alignment = spec.alignment},
        memory_out);
}

typedef struct graph_free_spec {
    void *memory;
    size_t element_count;
    size_t element_size;
    size_t alignment;
} graph_free_spec;

static void graph_deallocate_array(sxml_allocator allocator,
                                   graph_free_spec spec) {
    if (spec.memory == NULL) {
        return;
    }
    (void)spec.element_count;
    (void)spec.element_size;
    (void)spec.alignment;
    sxml_allocator_release(allocator, spec.memory);
}

static size_t graph_next_capacity(size_t current_capacity,
                                  size_t minimum_capacity) {
    size_t capacity = current_capacity == 0 ? SXML_GRAPH_INITIAL_CAPACITY
                                            : current_capacity;
    while (capacity < minimum_capacity) {
        if (capacity > SIZE_MAX / 2U) {
            return minimum_capacity;
        }
        capacity *= 2U;
    }
    return capacity;
}

/* ----------------------------------------------------- Vertex hash table */

static sxml_status graph_rehash_slots(sxml_graph *graph,
                                      size_t new_slot_count) {
    void *memory = NULL;
    const sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = new_slot_count,
                           .element_size = sizeof(sxml_graph_slot),
                           .alignment = alignof(sxml_graph_slot)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_graph_slot *new_slots = memory;
    memset(new_slots, 0, new_slot_count * sizeof(sxml_graph_slot));
    const size_t mask = new_slot_count - 1U;
    for (size_t old_index = 0; old_index < graph->slot_count; old_index += 1) {
        const sxml_graph_slot existing = graph->slots[old_index];
        if (existing.vertex_number == 0) {
            continue;
        }
        size_t slot_index = (size_t)existing.key_hash & mask;
        while (new_slots[slot_index].vertex_number != 0) {
            slot_index = (slot_index + 1U) & mask;
        }
        new_slots[slot_index] = existing;
    }
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->slots,
                          .element_count = graph->slot_count,
                          .element_size = sizeof(sxml_graph_slot),
                          .alignment = alignof(sxml_graph_slot)});
    graph->slots = new_slots;
    graph->slot_count = new_slot_count;
    return SXML_STATUS_OK;
}

static sxml_status graph_ensure_slot_capacity(sxml_graph *graph) {
    if (graph->slot_count == 0) {
        return graph_rehash_slots(graph, SXML_GRAPH_INITIAL_SLOT_COUNT);
    }
    /* Keep load factor <= 0.7. */
    if ((graph->vertex_count + 1U) * 10U <= graph->slot_count * 7U) {
        return SXML_STATUS_OK;
    }
    if (graph->slot_count > SIZE_MAX / 2U) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    return graph_rehash_slots(graph, graph->slot_count * 2U);
}

static sxml_status graph_ensure_vertex_capacity(sxml_graph *graph,
                                                size_t required_count) {
    if (required_count <= graph->vertex_capacity) {
        return SXML_STATUS_OK;
    }
    const size_t new_capacity =
        graph_next_capacity(graph->vertex_capacity, required_count);
    void *memory = NULL;
    const sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = new_capacity,
                           .element_size = sizeof(sxml_item),
                           .alignment = alignof(sxml_item)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item *new_vertices = memory;
    if (graph->vertex_count > 0) {
        memcpy(new_vertices, graph->vertices,
               graph->vertex_count * sizeof(sxml_item));
    }
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->vertices,
                          .element_count = graph->vertex_capacity,
                          .element_size = sizeof(sxml_item),
                          .alignment = alignof(sxml_item)});
    graph->vertices = new_vertices;
    graph->vertex_capacity = new_capacity;
    return SXML_STATUS_OK;
}

static sxml_status graph_ensure_offset_capacity(sxml_graph *graph,
                                                size_t required_count) {
    if (required_count <= graph->offset_capacity) {
        return SXML_STATUS_OK;
    }
    const size_t new_capacity =
        graph_next_capacity(graph->offset_capacity, required_count);
    void *memory = NULL;
    const sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = new_capacity,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (memory == NULL) {
        /* The new capacity is above the required count, so not 0. */
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    uint32_t *new_offsets = memory;
    if (graph->offset_capacity > 0) {
        memcpy(new_offsets, graph->offsets,
               graph->offset_capacity * sizeof(uint32_t));
    }
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->offsets,
                          .element_count = graph->offset_capacity,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph->offsets = new_offsets;
    graph->offset_capacity = new_capacity;
    return SXML_STATUS_OK;
}

static sxml_status graph_ensure_edge_capacity(sxml_graph *graph,
                                              size_t required_count) {
    if (required_count <= graph->edge_capacity) {
        return SXML_STATUS_OK;
    }
    const size_t new_capacity =
        graph_next_capacity(graph->edge_capacity, required_count);
    void *memory = NULL;
    const sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = new_capacity,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (memory == NULL) {
        /* The new capacity is above the required count, so not 0. */
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    uint32_t *new_targets = memory;
    if (graph->edge_count > 0) {
        memcpy(new_targets, graph->targets,
               graph->edge_count * sizeof(uint32_t));
    }
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->targets,
                          .element_count = graph->edge_capacity,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph->targets = new_targets;
    graph->edge_capacity = new_capacity;
    return SXML_STATUS_OK;
}

void sxml_graph_find_vertex(const sxml_graph *graph, sxml_item vertex_key,
                            sxml_graph_vertex_lookup *lookup) {
    *lookup = (sxml_graph_vertex_lookup){.is_found = false, .vertex_index = 0};
    if (graph->slot_count == 0) {
        return;
    }
    const uint64_t key_hash = sxml_atomic_item_hash(vertex_key);
    const size_t mask = graph->slot_count - 1U;
    size_t slot_index = (size_t)key_hash & mask;
    for (;;) {
        const sxml_graph_slot slot = graph->slots[slot_index];
        if (slot.vertex_number == 0) {
            return;
        }
        const uint32_t candidate = slot.vertex_number - 1U;
        if (slot.key_hash == key_hash &&
            sxml_atomic_item_is_atomic_equal(graph->vertices[candidate],
                                             vertex_key)) {
            lookup->is_found = true;
            lookup->vertex_index = candidate;
            return;
        }
        slot_index = (slot_index + 1U) & mask;
    }
}

static sxml_status graph_intern_vertex_raw(sxml_graph *graph,
                                           sxml_item vertex_key,
                                           uint32_t *vertex_index) {
    sxml_graph_vertex_lookup lookup;
    sxml_graph_find_vertex(graph, vertex_key, &lookup);
    if (lookup.is_found) {
        *vertex_index = lookup.vertex_index;
        return SXML_STATUS_OK;
    }
    if (graph->vertex_count >= (size_t)UINT32_MAX - 1U) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    sxml_status status = graph_ensure_slot_capacity(graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = graph_ensure_vertex_capacity(graph, graph->vertex_count + 1U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint32_t assigned = (uint32_t)graph->vertex_count;
    sxml_item_retain(vertex_key);
    graph->vertices[assigned] = vertex_key;
    graph->vertex_count += 1U;

    const uint64_t key_hash = sxml_atomic_item_hash(vertex_key);
    const size_t mask = graph->slot_count - 1U;
    size_t slot_index = (size_t)key_hash & mask;
    while (graph->slots[slot_index].vertex_number != 0) {
        slot_index = (slot_index + 1U) & mask;
    }
    graph->slots[slot_index] = (sxml_graph_slot){
        .key_hash = key_hash,
        .vertex_number = assigned + 1U,
    };
    *vertex_index = assigned;
    return SXML_STATUS_OK;
}

SXML_NODISCARD sxml_status sxml_graph_intern_isolated_vertex(
    sxml_graph *graph, sxml_item vertex_key, uint32_t *vertex_index) {
    const size_t previous_count = graph->vertex_count;
    sxml_status status = graph_intern_vertex_raw(graph, vertex_key, vertex_index);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (graph->vertex_count > previous_count) {
        status = graph_ensure_offset_capacity(graph, graph->vertex_count + 1U);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (previous_count == 0) {
            graph->offsets[0] = 0;
        }
        graph->offsets[graph->vertex_count] = (uint32_t)graph->edge_count;
    }
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Graph construction */

typedef struct graph_dedup_state {
    uint32_t *stamps;
    size_t capacity;
    uint32_t current_source;
} graph_dedup_state;

static sxml_status graph_dedup_ensure(sxml_allocator allocator,
                                      graph_dedup_state *dedup,
                                      size_t required_count) {
    if (required_count <= dedup->capacity) {
        return SXML_STATUS_OK;
    }
    const size_t new_capacity =
        graph_next_capacity(dedup->capacity, required_count);
    void *memory = NULL;
    const sxml_status status = graph_allocate_array(
        allocator,
        (graph_array_spec){.element_count = new_capacity,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (memory == NULL) {
        /* The new capacity is above the required count, so not 0. */
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    uint32_t *new_stamps = memory;
    if (dedup->capacity > 0) {
        memcpy(new_stamps, dedup->stamps, dedup->capacity * sizeof(uint32_t));
    }
    for (size_t index = dedup->capacity; index < new_capacity; index += 1) {
        new_stamps[index] = UINT32_MAX;
    }
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = dedup->stamps,
                          .element_count = dedup->capacity,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    dedup->stamps = new_stamps;
    dedup->capacity = new_capacity;
    return SXML_STATUS_OK;
}

typedef struct graph_target_append {
    sxml_item target_item;
    sxml_graph_error *graph_error;
    graph_dedup_state *dedup;
} graph_target_append;

static sxml_status graph_append_target_item(sxml_graph *graph,
                                            graph_target_append *append) {
    if (sxml_item_get_kind(append->target_item) != SXML_ITEM_KIND_ATOMIC) {
        *append->graph_error = SXML_GRAPH_ERROR_INVALID_GRAPH;
        return SXML_STATUS_DYNAMIC_ERROR;
    }
    uint32_t target_vertex = 0;
    sxml_status status =
        graph_intern_vertex_raw(graph, append->target_item, &target_vertex);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = graph_dedup_ensure(graph->allocator, append->dedup,
                                graph->vertex_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (target_vertex >= append->dedup->capacity) {
        /* The table holds every vertex interned: not reached. */
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    if (append->dedup->stamps[target_vertex] == append->dedup->current_source) {
        return SXML_STATUS_OK;
    }
    append->dedup->stamps[target_vertex] = append->dedup->current_source;
    if (graph->edge_count >= (size_t)UINT32_MAX - 1U) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    status = graph_ensure_edge_capacity(graph, graph->edge_count + 1U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    graph->targets[graph->edge_count] = target_vertex;
    graph->edge_count += 1U;
    return SXML_STATUS_OK;
}

typedef struct graph_adjacency_read {
    sxml_sequence adjacency_value;
    sxml_error_record *error_record;
    sxml_graph_error *graph_error;
    graph_dedup_state *dedup;
} graph_adjacency_read;

static sxml_status graph_read_adjacency_edges(sxml_graph *graph,
                                              graph_adjacency_read *read) {
    sxml_sequence_iterator iterator =
        sxml_sequence_iterator_start(read->adjacency_value);
    sxml_iteration_step first_step = {.has_item = false};
    sxml_status status = sxml_sequence_iterator_next(
        &iterator, read->error_record, &first_step);
    if (status != SXML_STATUS_OK || !first_step.has_item) {
        return status;
    }
    if (sxml_item_get_kind(first_step.item) == SXML_ITEM_KIND_ARRAY) {
        /* A single array(*) of atomic successor keys. */
        sxml_iteration_step second_step = {.has_item = false};
        status = sxml_sequence_iterator_next(&iterator, read->error_record,
                                             &second_step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (second_step.has_item) {
            *read->graph_error = SXML_GRAPH_ERROR_INVALID_GRAPH;
            return SXML_STATUS_DYNAMIC_ERROR;
        }
        size_t array_size = 0;
        status = sxml_array_get_size(first_step.item, &array_size);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        uint64_t step_pending = 0;
        for (size_t member_index = 0; member_index < array_size;
             member_index += 1) {
            step_pending += 1U;
            if (step_pending >= SXML_GRAPH_STEP_BATCH) {
                status = graph_charge_steps(graph, step_pending);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                step_pending = 0;
            }
            sxml_sequence member = sxml_sequence_empty();
            status = sxml_array_get_member(first_step.item, member_index,
                                           &member);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            sxml_sequence_iterator member_iterator =
                sxml_sequence_iterator_start(member);
            sxml_iteration_step member_first = {.has_item = false};
            status = sxml_sequence_iterator_next(
                &member_iterator, read->error_record, &member_first);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (!member_first.has_item) {
                *read->graph_error = SXML_GRAPH_ERROR_INVALID_GRAPH;
                return SXML_STATUS_DYNAMIC_ERROR;
            }
            sxml_iteration_step member_second = {.has_item = false};
            status = sxml_sequence_iterator_next(
                &member_iterator, read->error_record, &member_second);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (member_second.has_item) {
                *read->graph_error = SXML_GRAPH_ERROR_INVALID_GRAPH;
                return SXML_STATUS_DYNAMIC_ERROR;
            }
            graph_target_append append = {
                .target_item = member_first.item,
                .graph_error = read->graph_error,
                .dedup = read->dedup,
            };
            status = graph_append_target_item(graph, &append);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        return graph_charge_steps(graph, step_pending);
    }

    /* Otherwise a sequence of atomic successor keys. */
    graph_target_append first_append = {
        .target_item = first_step.item,
        .graph_error = read->graph_error,
        .dedup = read->dedup,
    };
    status = graph_append_target_item(graph, &first_append);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint64_t step_pending = 1U;
    for (;;) {
        sxml_iteration_step next_step = {.has_item = false};
        status = sxml_sequence_iterator_next(&iterator, read->error_record,
                                             &next_step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!next_step.has_item) {
            break;
        }
        step_pending += 1U;
        if (step_pending >= SXML_GRAPH_STEP_BATCH) {
            status = graph_charge_steps(graph, step_pending);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            step_pending = 0;
        }
        graph_target_append next_append = {
            .target_item = next_step.item,
            .graph_error = read->graph_error,
            .dedup = read->dedup,
        };
        status = graph_append_target_item(graph, &next_append);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return graph_charge_steps(graph, step_pending);
}

sxml_status sxml_graph_build(const sxml_graph_build_request *request,
                             sxml_graph *graph) {
    *graph = (sxml_graph){
        .allocator = request->allocator,
        .meter = request->meter,
    };
    *request->graph_error = SXML_GRAPH_ERROR_NONE;

    size_t explicit_count = 0;
    sxml_status status = sxml_map_get_size(request->map_item, &explicit_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    /* Pass 1: intern every explicit key in map entry order. */
    sxml_map_entry_cursor cursor;
    status = sxml_map_entry_cursor_start(request->map_item, &cursor);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint64_t step_pending = 1U;
    for (;;) {
        sxml_map_entry_step entry_step = {.has_entry = false};
        status = sxml_map_entry_cursor_next(&cursor, &entry_step);
        if (status != SXML_STATUS_OK) {
            sxml_graph_release(graph);
            return status;
        }
        if (!entry_step.has_entry) {
            break;
        }
        uint32_t vertex_index = 0;
        status =
            graph_intern_vertex_raw(graph, entry_step.entry.key, &vertex_index);
        if (status != SXML_STATUS_OK) {
            sxml_graph_release(graph);
            return status;
        }
        step_pending += 1U;
        if (step_pending >= SXML_GRAPH_STEP_BATCH) {
            status = graph_charge_steps(graph, step_pending);
            if (status != SXML_STATUS_OK) {
                sxml_graph_release(graph);
                return status;
            }
            step_pending = 0;
        }
    }
    status = graph_charge_steps(graph, step_pending);
    if (status != SXML_STATUS_OK) {
        sxml_graph_release(graph);
        return status;
    }

    if (explicit_count >= (size_t)UINT32_MAX - 1U) {
        /* More vertices than graph_intern_vertex_raw admits. */
        sxml_graph_release(graph);
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    status = graph_ensure_offset_capacity(graph, explicit_count + 1U);
    if (status != SXML_STATUS_OK) {
        sxml_graph_release(graph);
        return status;
    }
    graph->offsets[0] = 0;

    /* Pass 2: collect outgoing edges and intern implicit sinks. */
    graph_dedup_state dedup = {
        .stamps = NULL, .capacity = 0, .current_source = 0};
    status = sxml_map_entry_cursor_start(request->map_item, &cursor);
    uint32_t source_vertex = 0;
    while (status == SXML_STATUS_OK) {
        sxml_map_entry_step entry_step = {.has_entry = false};
        status = sxml_map_entry_cursor_next(&cursor, &entry_step);
        if (status != SXML_STATUS_OK || !entry_step.has_entry) {
            break;
        }
        dedup.current_source = source_vertex;
        graph_adjacency_read adjacency_read = {
            .adjacency_value = entry_step.entry.value,
            .error_record = request->error_record,
            .graph_error = request->graph_error,
            .dedup = &dedup,
        };
        status = graph_read_adjacency_edges(graph, &adjacency_read);
        if (status != SXML_STATUS_OK) {
            break;
        }
        graph->offsets[source_vertex + 1U] = (uint32_t)graph->edge_count;
        source_vertex += 1U;
    }
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = dedup.stamps,
                          .element_count = dedup.capacity,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    if (status != SXML_STATUS_OK) {
        sxml_graph_release(graph);
        return status;
    }

    /* Fill offsets for implicit sink vertices (out-degree 0). */
    status = graph_ensure_offset_capacity(graph, graph->vertex_count + 1U);
    if (status != SXML_STATUS_OK) {
        sxml_graph_release(graph);
        return status;
    }
    for (size_t sink_index = explicit_count; sink_index < graph->vertex_count;
         sink_index += 1) {
        graph->offsets[sink_index + 1U] = (uint32_t)graph->edge_count;
    }
    return SXML_STATUS_OK;
}

void sxml_graph_release(sxml_graph *graph) {
    if (graph == NULL) {
        return;
    }
    for (size_t vertex_index = 0; vertex_index < graph->vertex_count;
         vertex_index += 1) {
        sxml_item_release(graph->vertices[vertex_index]);
    }
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->vertices,
                          .element_count = graph->vertex_capacity,
                          .element_size = sizeof(sxml_item),
                          .alignment = alignof(sxml_item)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->offsets,
                          .element_count = graph->offset_capacity,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->targets,
                          .element_count = graph->edge_capacity,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = graph->slots,
                          .element_count = graph->slot_count,
                          .element_size = sizeof(sxml_graph_slot),
                          .alignment = alignof(sxml_graph_slot)});
    *graph = (sxml_graph){0};
}

void sxml_graph_csr_release(sxml_allocator allocator, sxml_graph_csr *csr) {
    if (csr == NULL) {
        return;
    }
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = csr->offsets,
                          .element_count = csr->vertex_count + 1U,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = csr->targets,
                          .element_count = csr->edge_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    *csr = (sxml_graph_csr){0};
}

void sxml_graph_vertex_list_release(sxml_allocator allocator,
                                    sxml_graph_vertex_list *list) {
    if (list == NULL) {
        return;
    }
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = list->vertices,
                          .element_count = list->vertex_capacity,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    *list = (sxml_graph_vertex_list){0};
}

void sxml_graph_components_release(sxml_allocator allocator,
                                   sxml_graph_components *components) {
    if (components == NULL) {
        return;
    }
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = components->offsets,
                          .element_count = components->component_count + 1U,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = components->members,
                          .element_count = components->member_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    *components = (sxml_graph_components){0};
}

void sxml_graph_dominator_tree_release(sxml_allocator allocator,
                                       sxml_graph_dominator_tree *tree) {
    if (tree == NULL) {
        return;
    }
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = tree->rpo_vertices,
                          .element_count = tree->reachable_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = tree->immediate_dominators,
                          .element_count = tree->reachable_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    sxml_graph_csr_release(allocator, &tree->children);
    sxml_graph_csr_release(allocator, &tree->frontiers);
    *tree = (sxml_graph_dominator_tree){0};
}

/* --------------------------------------------------- Predecessor CSR */

sxml_status sxml_graph_build_predecessors(const sxml_graph *graph,
                                          sxml_graph_csr *predecessors) {
    *predecessors = (sxml_graph_csr){0};
    const size_t vertex_count = graph->vertex_count;
    const size_t edge_count = graph->edge_count;
    sxml_status status = graph_charge_steps(
        graph, (uint64_t)vertex_count + (uint64_t)edge_count + 1U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *offsets_memory = NULL;
    status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count + 1U,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &offsets_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *targets_memory = NULL;
    status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = edge_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &targets_memory);
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = offsets_memory,
                              .element_count = vertex_count + 1U,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        return status;
    }
    void *write_memory = NULL;
    status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &write_memory);
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = targets_memory,
                              .element_count = edge_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = offsets_memory,
                              .element_count = vertex_count + 1U,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        return status;
    }

    uint32_t *offsets = offsets_memory;
    uint32_t *targets = targets_memory;
    uint32_t *write_cursors = write_memory;
    memset(offsets, 0, (vertex_count + 1U) * sizeof(uint32_t));
    for (size_t edge_index = 0; edge_index < edge_count; edge_index += 1) {
        const uint32_t target_vertex = graph->targets[edge_index];
        offsets[target_vertex + 1U] += 1U;
    }
    for (size_t vertex_index = 0; vertex_index < vertex_count;
         vertex_index += 1) {
        offsets[vertex_index + 1U] += offsets[vertex_index];
        write_cursors[vertex_index] = offsets[vertex_index];
    }
    for (size_t source_vertex = 0; source_vertex < vertex_count;
         source_vertex += 1) {
        const uint32_t begin_edge = graph->offsets[source_vertex];
        const uint32_t end_edge = graph->offsets[source_vertex + 1U];
        for (uint32_t edge_index = begin_edge; edge_index < end_edge;
             edge_index += 1) {
            const uint32_t target_vertex = graph->targets[edge_index];
            targets[write_cursors[target_vertex]] = (uint32_t)source_vertex;
            write_cursors[target_vertex] += 1U;
        }
    }
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = write_cursors,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    *predecessors = (sxml_graph_csr){
        .offsets = offsets,
        .targets = targets,
        .vertex_count = vertex_count,
        .edge_count = edge_count,
    };
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Binary min-heap */

typedef struct graph_min_heap {
    uint32_t *entries;
    size_t count;
} graph_min_heap;

static void graph_min_heap_push(graph_min_heap *heap, uint32_t vertex_index) {
    size_t child = heap->count;
    heap->entries[child] = vertex_index;
    heap->count += 1U;
    while (child > 0) {
        const size_t parent = (child - 1U) / 2U;
        if (heap->entries[parent] <= heap->entries[child]) {
            break;
        }
        const uint32_t swapped = heap->entries[parent];
        heap->entries[parent] = heap->entries[child];
        heap->entries[child] = swapped;
        child = parent;
    }
}

static uint32_t graph_min_heap_pop(graph_min_heap *heap) {
    const uint32_t minimum = heap->entries[0];
    heap->count -= 1U;
    if (heap->count == 0) {
        return minimum;
    }
    heap->entries[0] = heap->entries[heap->count];
    size_t parent = 0;
    for (;;) {
        const size_t left_child = parent * 2U + 1U;
        if (left_child >= heap->count) {
            break;
        }
        size_t smallest = left_child;
        const size_t right_child = left_child + 1U;
        if (right_child < heap->count &&
            heap->entries[right_child] < heap->entries[left_child]) {
            smallest = right_child;
        }
        if (heap->entries[parent] <= heap->entries[smallest]) {
            break;
        }
        const uint32_t swapped = heap->entries[parent];
        heap->entries[parent] = heap->entries[smallest];
        heap->entries[smallest] = swapped;
        parent = smallest;
    }
    return minimum;
}

/* --------------------------------------------------------- Reachability */

typedef struct graph_dfs_frame {
    uint32_t vertex_index;
    uint32_t next_edge;
} graph_dfs_frame;

static void graph_reverse_vertices(uint32_t *vertices, size_t vertex_count) {
    size_t left_index = 0;
    size_t right_index = vertex_count;
    while (left_index + 1U < right_index) {
        right_index -= 1U;
        const uint32_t swapped = vertices[left_index];
        vertices[left_index] = vertices[right_index];
        vertices[right_index] = swapped;
        left_index += 1U;
    }
}

sxml_status sxml_graph_reachable(const sxml_graph *graph,
                                 const sxml_graph_reachable_request *request,
                                 sxml_graph_vertex_list *output) {
    *output = (sxml_graph_vertex_list){0};
    const size_t vertex_count = graph->vertex_count;
    if (vertex_count == 0 || request->root_count == 0) {
        return SXML_STATUS_OK;
    }
    void *visited_memory = NULL;
    sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint8_t),
                           .alignment = alignof(uint8_t)},
        &visited_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *output_memory = NULL;
    status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &output_memory);
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = visited_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint8_t),
                              .alignment = alignof(uint8_t)});
        return status;
    }
    uint8_t *visited = visited_memory;
    uint32_t *result_vertices = output_memory;
    memset(visited, 0, vertex_count);
    size_t result_count = 0;

    if (request->order == SXML_GRAPH_ORDER_BFS) {
        void *queue_memory = NULL;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &queue_memory);
        if (status == SXML_STATUS_OK) {
            uint32_t *queue = queue_memory;
            size_t queue_head = 0;
            size_t queue_tail = 0;
            if (request->include_roots) {
                for (size_t root_index = 0; root_index < request->root_count;
                     root_index += 1) {
                    const uint32_t root_vertex = request->roots[root_index];
                    if (visited[root_vertex] == 0) {
                        visited[root_vertex] = 1U;
                        queue[queue_tail] = root_vertex;
                        queue_tail += 1U;
                    }
                }
            } else {
                for (size_t root_index = 0; root_index < request->root_count;
                     root_index += 1) {
                    const uint32_t root_vertex = request->roots[root_index];
                    const uint32_t begin_edge = graph->offsets[root_vertex];
                    const uint32_t end_edge = graph->offsets[root_vertex + 1U];
                    for (uint32_t edge_index = begin_edge;
                         edge_index < end_edge; edge_index += 1) {
                        const uint32_t neighbor = graph->targets[edge_index];
                        if (visited[neighbor] == 0) {
                            visited[neighbor] = 1U;
                            queue[queue_tail] = neighbor;
                            queue_tail += 1U;
                        }
                    }
                }
            }
            uint64_t step_pending = 1U;
            while (queue_head < queue_tail) {
                const uint32_t current = queue[queue_head];
                queue_head += 1U;
                result_vertices[result_count] = current;
                result_count += 1U;
                const uint32_t begin_edge = graph->offsets[current];
                const uint32_t end_edge = graph->offsets[current + 1U];
                step_pending += (uint64_t)(end_edge - begin_edge) + 1U;
                if (step_pending >= SXML_GRAPH_STEP_BATCH) {
                    status = graph_charge_steps(graph, step_pending);
                    if (status != SXML_STATUS_OK) {
                        break;
                    }
                    step_pending = 0;
                }
                for (uint32_t edge_index = begin_edge; edge_index < end_edge;
                     edge_index += 1) {
                    const uint32_t neighbor = graph->targets[edge_index];
                    if (visited[neighbor] == 0) {
                        visited[neighbor] = 1U;
                        queue[queue_tail] = neighbor;
                        queue_tail += 1U;
                    }
                }
            }
            if (status == SXML_STATUS_OK) {
                status = graph_charge_steps(graph, step_pending);
            }
            graph_deallocate_array(
                graph->allocator,
                (graph_free_spec){.memory = queue,
                                  .element_count = vertex_count,
                                  .element_size = sizeof(uint32_t),
                                  .alignment = alignof(uint32_t)});
        }
    } else {
        /* Iterative DFS for preorder, postorder, and RPO. */
        void *stack_memory = NULL;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(graph_dfs_frame),
                               .alignment = alignof(graph_dfs_frame)},
            &stack_memory);
        if (status == SXML_STATUS_OK) {
            graph_dfs_frame *stack = stack_memory;
            size_t seed_capacity =
                request->include_roots ? request->root_count : graph->edge_count;
            uint32_t *seed_vertices = NULL;
            size_t seed_count = 0;
            if (!request->include_roots && seed_capacity > 0) {
                void *seed_memory = NULL;
                status = graph_allocate_array(
                    graph->allocator,
                    (graph_array_spec){.element_count = seed_capacity,
                                       .element_size = sizeof(uint32_t),
                                       .alignment = alignof(uint32_t)},
                    &seed_memory);
                if (status == SXML_STATUS_OK) {
                    seed_vertices = seed_memory;
                    for (size_t root_index = 0;
                         root_index < request->root_count; root_index += 1) {
                        const uint32_t root_vertex = request->roots[root_index];
                        const uint32_t begin_edge = graph->offsets[root_vertex];
                        const uint32_t end_edge =
                            graph->offsets[root_vertex + 1U];
                        for (uint32_t edge_index = begin_edge;
                             edge_index < end_edge; edge_index += 1) {
                            seed_vertices[seed_count] =
                                graph->targets[edge_index];
                            seed_count += 1U;
                        }
                    }
                }
            }
            const uint32_t *active_seeds =
                request->include_roots ? request->roots : seed_vertices;
            const size_t active_seed_count =
                request->include_roots ? request->root_count : seed_count;
            uint64_t step_pending = 1U;
            for (size_t seed_index = 0;
                 status == SXML_STATUS_OK && seed_index < active_seed_count;
                 seed_index += 1) {
                const uint32_t start_vertex = active_seeds[seed_index];
                if (visited[start_vertex] != 0) {
                    continue;
                }
                visited[start_vertex] = 1U;
                if (request->order == SXML_GRAPH_ORDER_PREORDER) {
                    result_vertices[result_count] = start_vertex;
                    result_count += 1U;
                }
                size_t stack_depth = 1U;
                stack[0] = (graph_dfs_frame){
                    .vertex_index = start_vertex,
                    .next_edge = graph->offsets[start_vertex],
                };
                while (stack_depth > 0) {
                    graph_dfs_frame *frame = &stack[stack_depth - 1U];
                    const uint32_t current = frame->vertex_index;
                    const uint32_t end_edge = graph->offsets[current + 1U];
                    step_pending += 1U;
                    if (step_pending >= SXML_GRAPH_STEP_BATCH) {
                        status = graph_charge_steps(graph, step_pending);
                        if (status != SXML_STATUS_OK) {
                            break;
                        }
                        step_pending = 0;
                    }
                    if (frame->next_edge < end_edge) {
                        const uint32_t neighbor =
                            graph->targets[frame->next_edge];
                        frame->next_edge += 1U;
                        if (visited[neighbor] == 0) {
                            visited[neighbor] = 1U;
                            if (request->order == SXML_GRAPH_ORDER_PREORDER) {
                                result_vertices[result_count] = neighbor;
                                result_count += 1U;
                            }
                            stack[stack_depth] = (graph_dfs_frame){
                                .vertex_index = neighbor,
                                .next_edge = graph->offsets[neighbor],
                            };
                            stack_depth += 1U;
                        }
                    } else {
                        stack_depth -= 1U;
                        if (request->order == SXML_GRAPH_ORDER_POSTORDER ||
                            request->order == SXML_GRAPH_ORDER_RPO) {
                            result_vertices[result_count] = current;
                            result_count += 1U;
                        }
                    }
                }
            }
            if (status == SXML_STATUS_OK) {
                status = graph_charge_steps(graph, step_pending);
            }
            if (status == SXML_STATUS_OK &&
                request->order == SXML_GRAPH_ORDER_RPO) {
                graph_reverse_vertices(result_vertices, result_count);
            }
            graph_deallocate_array(
                graph->allocator,
                (graph_free_spec){.memory = seed_vertices,
                                  .element_count = seed_capacity,
                                  .element_size = sizeof(uint32_t),
                                  .alignment = alignof(uint32_t)});
            graph_deallocate_array(
                graph->allocator,
                (graph_free_spec){.memory = stack,
                                  .element_count = vertex_count,
                                  .element_size = sizeof(graph_dfs_frame),
                                  .alignment = alignof(graph_dfs_frame)});
        }
    }

    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = visited,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint8_t),
                          .alignment = alignof(uint8_t)});
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = result_vertices,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        return status;
    }
    *output = (sxml_graph_vertex_list){
        .vertices = result_vertices,
        .vertex_count = result_count,
        .vertex_capacity = vertex_count,
    };
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Topological sort */

sxml_status sxml_graph_topological_sort(const sxml_graph *graph,
                                        sxml_graph_vertex_list *output,
                                        sxml_graph_error *graph_error) {
    *output = (sxml_graph_vertex_list){0};
    *graph_error = SXML_GRAPH_ERROR_NONE;
    const size_t vertex_count = graph->vertex_count;
    if (vertex_count == 0) {
        return SXML_STATUS_OK;
    }
    void *in_degree_memory = NULL;
    sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &in_degree_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *heap_memory = NULL;
    status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &heap_memory);
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = in_degree_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        return status;
    }
    void *output_memory = NULL;
    status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &output_memory);
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = heap_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = in_degree_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        return status;
    }

    uint32_t *in_degrees = in_degree_memory;
    uint32_t *result_vertices = output_memory;
    memset(in_degrees, 0, vertex_count * sizeof(uint32_t));
    for (size_t edge_index = 0; edge_index < graph->edge_count;
         edge_index += 1) {
        in_degrees[graph->targets[edge_index]] += 1U;
    }
    graph_min_heap heap = {.entries = heap_memory, .count = 0};
    for (size_t vertex_index = 0; vertex_index < vertex_count;
         vertex_index += 1) {
        if (in_degrees[vertex_index] == 0) {
            graph_min_heap_push(&heap, (uint32_t)vertex_index);
        }
    }

    size_t result_count = 0;
    uint64_t step_pending = (uint64_t)vertex_count + 1U;
    while (heap.count > 0) {
        const uint32_t current = graph_min_heap_pop(&heap);
        result_vertices[result_count] = current;
        result_count += 1U;
        const uint32_t begin_edge = graph->offsets[current];
        const uint32_t end_edge = graph->offsets[current + 1U];
        step_pending += (uint64_t)(end_edge - begin_edge) + 1U;
        if (step_pending >= SXML_GRAPH_STEP_BATCH) {
            status = graph_charge_steps(graph, step_pending);
            if (status != SXML_STATUS_OK) {
                break;
            }
            step_pending = 0;
        }
        for (uint32_t edge_index = begin_edge; edge_index < end_edge;
             edge_index += 1) {
            const uint32_t target_vertex = graph->targets[edge_index];
            in_degrees[target_vertex] -= 1U;
            if (in_degrees[target_vertex] == 0) {
                graph_min_heap_push(&heap, target_vertex);
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        status = graph_charge_steps(graph, step_pending);
    }

    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = heap_memory,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = in_degree_memory,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});

    if (status == SXML_STATUS_OK && result_count < vertex_count) {
        *graph_error = SXML_GRAPH_ERROR_CYCLE;
        status = SXML_STATUS_DYNAMIC_ERROR;
    }
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = result_vertices,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        return status;
    }
    *output = (sxml_graph_vertex_list){
        .vertices = result_vertices,
        .vertex_count = result_count,
        .vertex_capacity = vertex_count,
    };
    return SXML_STATUS_OK;
}

/* ------------------------------------------- Strongly connected components */

/* Iterative heapsort for a slice of uint32_t vertex indices (zero recursion). */
static void graph_sort_uint32_slice(uint32_t *values, size_t count) {
    if (count < 2U) {
        return;
    }
    size_t start = count / 2U;
    size_t end = count;
    while (end > 1U) {
        if (start > 0) {
            start -= 1U;
        } else {
            end -= 1U;
            const uint32_t swapped = values[end];
            values[end] = values[0];
            values[0] = swapped;
        }
        size_t root = start;
        for (;;) {
            const size_t left_child = root * 2U + 1U;
            if (left_child >= end) {
                break;
            }
            size_t largest = left_child;
            const size_t right_child = left_child + 1U;
            if (right_child < end && values[right_child] > values[left_child]) {
                largest = right_child;
            }
            if (values[root] >= values[largest]) {
                break;
            }
            const uint32_t swapped = values[root];
            values[root] = values[largest];
            values[largest] = swapped;
            root = largest;
        }
    }
}

typedef struct graph_tarjan_workspace {
    uint32_t *discovery;
    uint32_t *lowlink;
    uint8_t *on_stack;
    uint32_t *tarjan_stack;
    graph_dfs_frame *dfs_stack;
    uint32_t *raw_offsets;
    uint32_t *raw_members;
} graph_tarjan_workspace;

static void graph_tarjan_workspace_release(sxml_allocator allocator,
                                           size_t vertex_count,
                                           graph_tarjan_workspace *workspace) {
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->discovery,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->lowlink,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->on_stack,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint8_t),
                          .alignment = alignof(uint8_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->tarjan_stack,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->dfs_stack,
                          .element_count = vertex_count,
                          .element_size = sizeof(graph_dfs_frame),
                          .alignment = alignof(graph_dfs_frame)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->raw_offsets,
                          .element_count = vertex_count + 1U,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->raw_members,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
}

sxml_status sxml_graph_scc(const sxml_graph *graph,
                           sxml_graph_components *output) {
    *output = (sxml_graph_components){0};
    const size_t vertex_count = graph->vertex_count;
    if (vertex_count == 0) {
        return SXML_STATUS_OK;
    }
    graph_tarjan_workspace workspace = {0};
    void *memory = NULL;
    sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &memory);
    if (status == SXML_STATUS_OK) {
        workspace.discovery = memory;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
    }
    if (status == SXML_STATUS_OK) {
        workspace.lowlink = memory;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint8_t),
                               .alignment = alignof(uint8_t)},
            &memory);
    }
    if (status == SXML_STATUS_OK) {
        workspace.on_stack = memory;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
    }
    if (status == SXML_STATUS_OK) {
        workspace.tarjan_stack = memory;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(graph_dfs_frame),
                               .alignment = alignof(graph_dfs_frame)},
            &memory);
    }
    if (status == SXML_STATUS_OK) {
        workspace.dfs_stack = memory;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
    }
    if (status == SXML_STATUS_OK) {
        workspace.raw_offsets = memory;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        graph_tarjan_workspace_release(graph->allocator, vertex_count,
                                       &workspace);
        return status;
    }
    workspace.raw_members = memory;

    memset(workspace.discovery, 0, vertex_count * sizeof(uint32_t));
    memset(workspace.on_stack, 0, vertex_count);
    workspace.raw_offsets[0] = 0;

    uint32_t timer = 0;
    size_t tarjan_depth = 0;
    size_t component_count = 0;
    size_t member_written = 0;
    uint64_t step_pending = 1U;

    for (size_t start_vertex = 0;
         status == SXML_STATUS_OK && start_vertex < vertex_count;
         start_vertex += 1) {
        if (workspace.discovery[start_vertex] != 0) {
            continue;
        }
        timer += 1U;
        workspace.discovery[start_vertex] = timer;
        workspace.lowlink[start_vertex] = timer;
        workspace.tarjan_stack[tarjan_depth] = (uint32_t)start_vertex;
        tarjan_depth += 1U;
        workspace.on_stack[start_vertex] = 1U;
        size_t dfs_depth = 1U;
        workspace.dfs_stack[0] = (graph_dfs_frame){
            .vertex_index = (uint32_t)start_vertex,
            .next_edge = graph->offsets[start_vertex],
        };
        while (dfs_depth > 0) {
            graph_dfs_frame *frame = &workspace.dfs_stack[dfs_depth - 1U];
            const uint32_t current = frame->vertex_index;
            const uint32_t end_edge = graph->offsets[current + 1U];
            step_pending += 1U;
            if (step_pending >= SXML_GRAPH_STEP_BATCH) {
                status = graph_charge_steps(graph, step_pending);
                if (status != SXML_STATUS_OK) {
                    break;
                }
                step_pending = 0;
            }
            if (frame->next_edge < end_edge) {
                const uint32_t neighbor = graph->targets[frame->next_edge];
                frame->next_edge += 1U;
                if (workspace.discovery[neighbor] == 0) {
                    timer += 1U;
                    workspace.discovery[neighbor] = timer;
                    workspace.lowlink[neighbor] = timer;
                    workspace.tarjan_stack[tarjan_depth] = neighbor;
                    tarjan_depth += 1U;
                    workspace.on_stack[neighbor] = 1U;
                    workspace.dfs_stack[dfs_depth] = (graph_dfs_frame){
                        .vertex_index = neighbor,
                        .next_edge = graph->offsets[neighbor],
                    };
                    dfs_depth += 1U;
                } else if (workspace.on_stack[neighbor] != 0 &&
                           workspace.discovery[neighbor] <
                               workspace.lowlink[current]) {
                    workspace.lowlink[current] = workspace.discovery[neighbor];
                }
            } else {
                dfs_depth -= 1U;
                if (dfs_depth > 0) {
                    const uint32_t parent =
                        workspace.dfs_stack[dfs_depth - 1U].vertex_index;
                    if (workspace.lowlink[current] < workspace.lowlink[parent]) {
                        workspace.lowlink[parent] = workspace.lowlink[current];
                    }
                }
                if (workspace.lowlink[current] == workspace.discovery[current]) {
                    const size_t component_begin = member_written;
                    for (;;) {
                        tarjan_depth -= 1U;
                        const uint32_t member =
                            workspace.tarjan_stack[tarjan_depth];
                        workspace.on_stack[member] = 0;
                        workspace.raw_members[member_written] = member;
                        member_written += 1U;
                        if (member == current) {
                            break;
                        }
                    }
                    graph_sort_uint32_slice(
                        workspace.raw_members + component_begin,
                        member_written - component_begin);
                    component_count += 1U;
                    workspace.raw_offsets[component_count] =
                        (uint32_t)member_written;
                }
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        status = graph_charge_steps(graph, step_pending);
    }

    /* Reverse component order so edges across SCCs go forward (topological
       order of the condensation DAG). */
    void *final_offsets_memory = NULL;
    void *final_members_memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = component_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &final_offsets_memory);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &final_members_memory);
    }
    if (status == SXML_STATUS_OK) {
        uint32_t *final_offsets = final_offsets_memory;
        uint32_t *final_members = final_members_memory;
        final_offsets[0] = 0;
        size_t output_cursor = 0;
        for (size_t component_index = 0; component_index < component_count;
             component_index += 1) {
            const size_t source_component =
                component_count - 1U - component_index;
            const uint32_t begin = workspace.raw_offsets[source_component];
            const uint32_t end = workspace.raw_offsets[source_component + 1U];
            const size_t count = (size_t)(end - begin);
            memcpy(final_members + output_cursor, workspace.raw_members + begin,
                   count * sizeof(uint32_t));
            output_cursor += count;
            final_offsets[component_index + 1U] = (uint32_t)output_cursor;
        }
        *output = (sxml_graph_components){
            .offsets = final_offsets,
            .members = final_members,
            .component_count = component_count,
            .member_count = vertex_count,
        };
    } else {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = final_offsets_memory,
                              .element_count = component_count + 1U,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = final_members_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
    }
    graph_tarjan_workspace_release(graph->allocator, vertex_count, &workspace);
    return status;
}

/* -------------------------------------------------------- Shortest path */

sxml_status sxml_graph_shortest_path(const sxml_graph *graph,
                                     const sxml_graph_path_request *request,
                                     sxml_graph_vertex_list *output) {
    *output = (sxml_graph_vertex_list){0};
    const size_t vertex_count = graph->vertex_count;
    if (vertex_count == 0 || request->from_count == 0 ||
        request->to_count == 0) {
        return SXML_STATUS_OK;
    }

    void *target_memory = NULL;
    void *visited_memory = NULL;
    void *parent_memory = NULL;
    void *queue_memory = NULL;
    sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint8_t),
                           .alignment = alignof(uint8_t)},
        &target_memory);
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint8_t),
                               .alignment = alignof(uint8_t)},
            &visited_memory);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &parent_memory);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &queue_memory);
    }
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = queue_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = parent_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = visited_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint8_t),
                              .alignment = alignof(uint8_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = target_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint8_t),
                              .alignment = alignof(uint8_t)});
        return status;
    }

    uint8_t *is_target = target_memory;
    uint8_t *visited = visited_memory;
    uint32_t *parents = parent_memory;
    uint32_t *queue = queue_memory;
    memset(is_target, 0, vertex_count);
    memset(visited, 0, vertex_count);
    for (size_t target_index = 0; target_index < request->to_count;
         target_index += 1) {
        is_target[request->to_vertices[target_index]] = 1U;
    }

    size_t queue_head = 0;
    size_t queue_tail = 0;
    bool found_path = false;
    uint32_t found_vertex = 0;
    for (size_t start_index = 0; start_index < request->from_count;
         start_index += 1) {
        const uint32_t start_vertex = request->from_vertices[start_index];
        if (is_target[start_vertex] != 0) {
            found_path = true;
            found_vertex = start_vertex;
            parents[start_vertex] = UINT32_MAX;
            break;
        }
        if (visited[start_vertex] == 0) {
            visited[start_vertex] = 1U;
            parents[start_vertex] = UINT32_MAX;
            queue[queue_tail] = start_vertex;
            queue_tail += 1U;
        }
    }

    uint64_t step_pending = 1U;
    while (!found_path && queue_head < queue_tail) {
        const uint32_t current = queue[queue_head];
        queue_head += 1U;
        const uint32_t begin_edge = graph->offsets[current];
        const uint32_t end_edge = graph->offsets[current + 1U];
        step_pending += (uint64_t)(end_edge - begin_edge) + 1U;
        if (step_pending >= SXML_GRAPH_STEP_BATCH) {
            status = graph_charge_steps(graph, step_pending);
            if (status != SXML_STATUS_OK) {
                break;
            }
            step_pending = 0;
        }
        for (uint32_t edge_index = begin_edge; edge_index < end_edge;
             edge_index += 1) {
            const uint32_t neighbor = graph->targets[edge_index];
            if (visited[neighbor] != 0) {
                continue;
            }
            visited[neighbor] = 1U;
            parents[neighbor] = current;
            if (is_target[neighbor] != 0) {
                found_path = true;
                found_vertex = neighbor;
                break;
            }
            queue[queue_tail] = neighbor;
            queue_tail += 1U;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = graph_charge_steps(graph, step_pending);
    }

    if (status == SXML_STATUS_OK && found_path) {
        size_t path_length = 0;
        uint32_t cursor_vertex = found_vertex;
        while (cursor_vertex != UINT32_MAX) {
            path_length += 1U;
            cursor_vertex = parents[cursor_vertex];
        }
        void *path_memory = NULL;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = path_length,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &path_memory);
        if (status == SXML_STATUS_OK) {
            uint32_t *path_vertices = path_memory;
            size_t write_index = path_length;
            cursor_vertex = found_vertex;
            while (cursor_vertex != UINT32_MAX) {
                write_index -= 1U;
                path_vertices[write_index] = cursor_vertex;
                cursor_vertex = parents[cursor_vertex];
            }
            *output = (sxml_graph_vertex_list){
                .vertices = path_vertices,
                .vertex_count = path_length,
                .vertex_capacity = path_length,
            };
        }
    }

    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = queue,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = parents,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = visited,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint8_t),
                          .alignment = alignof(uint8_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = is_target,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint8_t),
                          .alignment = alignof(uint8_t)});
    return status;
}

/* ------------------------------------------- Fixpoint RPO priority rank */

sxml_status sxml_graph_compute_priority_ranks(
    const sxml_graph *graph, const sxml_graph_csr *predecessors,
    uint32_t *ranks) {
    const size_t vertex_count = graph->vertex_count;
    if (vertex_count == 0) {
        return SXML_STATUS_OK;
    }
    void *visited_memory = NULL;
    void *postorder_memory = NULL;
    void *stack_memory = NULL;
    sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint8_t),
                           .alignment = alignof(uint8_t)},
        &visited_memory);
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &postorder_memory);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(graph_dfs_frame),
                               .alignment = alignof(graph_dfs_frame)},
            &stack_memory);
    }
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = stack_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(graph_dfs_frame),
                              .alignment = alignof(graph_dfs_frame)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = postorder_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = visited_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint8_t),
                              .alignment = alignof(uint8_t)});
        return status;
    }

    uint8_t *visited = visited_memory;
    uint32_t *postorder = postorder_memory;
    graph_dfs_frame *stack = stack_memory;
    memset(visited, 0, vertex_count);
    size_t postorder_count = 0;

    /* Pass 0 starts from source vertices (in-degree 0); pass 1 covers any
       remaining cyclic components without entry sources. */
    for (unsigned pass_index = 0; pass_index < 2U; pass_index += 1) {
        for (size_t start_vertex = 0; start_vertex < vertex_count;
             start_vertex += 1) {
            if (visited[start_vertex] != 0) {
                continue;
            }
            if (pass_index == 0 &&
                predecessors->offsets[start_vertex + 1U] >
                    predecessors->offsets[start_vertex]) {
                continue;
            }
            visited[start_vertex] = 1U;
            size_t stack_depth = 1U;
            stack[0] = (graph_dfs_frame){
                .vertex_index = (uint32_t)start_vertex,
                .next_edge = graph->offsets[start_vertex],
            };
            while (stack_depth > 0) {
                graph_dfs_frame *frame = &stack[stack_depth - 1U];
                const uint32_t current = frame->vertex_index;
                const uint32_t end_edge = graph->offsets[current + 1U];
                if (frame->next_edge < end_edge) {
                    const uint32_t neighbor = graph->targets[frame->next_edge];
                    frame->next_edge += 1U;
                    if (visited[neighbor] == 0) {
                        visited[neighbor] = 1U;
                        stack[stack_depth] = (graph_dfs_frame){
                            .vertex_index = neighbor,
                            .next_edge = graph->offsets[neighbor],
                        };
                        stack_depth += 1U;
                    }
                } else {
                    stack_depth -= 1U;
                    postorder[postorder_count] = current;
                    postorder_count += 1U;
                }
            }
        }
    }

    for (size_t post_index = 0; post_index < postorder_count; post_index += 1) {
        const uint32_t vertex_index =
            postorder[postorder_count - 1U - post_index];
        ranks[vertex_index] = (uint32_t)post_index;
    }

    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = stack,
                          .element_count = vertex_count,
                          .element_size = sizeof(graph_dfs_frame),
                          .alignment = alignof(graph_dfs_frame)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = postorder,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = visited,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint8_t),
                          .alignment = alignof(uint8_t)});
    return SXML_STATUS_OK;
}

/* ------------------------------------------- Lengauer-Tarjan dominators */

typedef struct graph_lt_workspace {
    size_t vertex_count;
    size_t reachable_count;
    size_t reachable_edge_count;
    uint32_t *dfn_of_vertex;
    uint32_t *vertex_of_dfn;
    uint32_t *dfs_parent;
    uint32_t *rpo_of_dfn;
    uint32_t *pred_offsets;
    uint32_t *pred_targets;
    uint32_t *semi;
    uint32_t *ancestor;
    uint32_t *label;
    uint32_t *idom_dfn;
    uint32_t *bucket_head;
    uint32_t *bucket_next;
    uint32_t *compress_stack;
    uint32_t *scratch_cursors;
    uint32_t *frontier_stamps;
} graph_lt_workspace;

static void graph_lt_workspace_release(sxml_allocator allocator,
                                       graph_lt_workspace *workspace) {
    const size_t dfn_slots = workspace->reachable_count + 1U;
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->dfn_of_vertex,
                          .element_count = workspace->vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->vertex_of_dfn,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->dfs_parent,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->rpo_of_dfn,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->pred_offsets,
                          .element_count = dfn_slots + 1U,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->pred_targets,
                          .element_count = workspace->reachable_edge_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->semi,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->ancestor,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->label,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->idom_dfn,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->bucket_head,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->bucket_next,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->compress_stack,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->scratch_cursors,
                          .element_count = dfn_slots,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        allocator,
        (graph_free_spec){.memory = workspace->frontier_stamps,
                          .element_count = workspace->reachable_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
}

/* Iterative Lengauer-Tarjan EVAL with path compression (zero recursion). */
static uint32_t graph_lt_eval(graph_lt_workspace *workspace, uint32_t node) {
    if (workspace->ancestor[node] == 0) {
        return node;
    }
    size_t chain_length = 0;
    uint32_t current = node;
    while (workspace->ancestor[workspace->ancestor[current]] != 0) {
        workspace->compress_stack[chain_length] = current;
        chain_length += 1U;
        current = workspace->ancestor[current];
    }
    while (chain_length > 0) {
        chain_length -= 1U;
        const uint32_t child = workspace->compress_stack[chain_length];
        const uint32_t parent = workspace->ancestor[child];
        if (workspace->semi[workspace->label[parent]] <
            workspace->semi[workspace->label[child]]) {
            workspace->label[child] = workspace->label[parent];
        }
        workspace->ancestor[child] = workspace->ancestor[parent];
    }
    return workspace->label[node];
}

static sxml_status graph_lt_allocate_tables(sxml_allocator allocator,
                                            graph_lt_workspace *workspace) {
    const size_t dfn_slots = workspace->reachable_count + 1U;
    uint32_t **targets[] = {
        &workspace->rpo_of_dfn,      &workspace->semi,
        &workspace->ancestor,        &workspace->label,
        &workspace->idom_dfn,        &workspace->bucket_head,
        &workspace->bucket_next,     &workspace->compress_stack,
        &workspace->scratch_cursors,
    };
    for (size_t table_index = 0;
         table_index < sizeof(targets) / sizeof(targets[0]); table_index += 1) {
        void *memory = NULL;
        const sxml_status status = graph_allocate_array(
            allocator,
            (graph_array_spec){.element_count = dfn_slots,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        *targets[table_index] = memory;
    }
    void *pred_offsets_memory = NULL;
    sxml_status status = graph_allocate_array(
        allocator,
        (graph_array_spec){.element_count = dfn_slots + 1U,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &pred_offsets_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    workspace->pred_offsets = pred_offsets_memory;

    void *pred_targets_memory = NULL;
    status = graph_allocate_array(
        allocator,
        (graph_array_spec){.element_count = workspace->reachable_edge_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &pred_targets_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    workspace->pred_targets = pred_targets_memory;

    void *stamps_memory = NULL;
    status = graph_allocate_array(
        allocator,
        (graph_array_spec){.element_count = workspace->reachable_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &stamps_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    workspace->frontier_stamps = stamps_memory;
    return SXML_STATUS_OK;
}

sxml_status sxml_graph_dominators(const sxml_graph *graph,
                                  uint32_t entry_vertex,
                                  sxml_graph_dominator_tree *output) {
    *output = (sxml_graph_dominator_tree){0};
    const size_t vertex_count = graph->vertex_count;
    if (vertex_count == 0 || entry_vertex >= vertex_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }

    graph_lt_workspace workspace = {.vertex_count = vertex_count};
    void *memory = NULL;
    sxml_status status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(uint32_t),
                           .alignment = alignof(uint32_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    workspace.dfn_of_vertex = memory;
    memset(workspace.dfn_of_vertex, 0, vertex_count * sizeof(uint32_t));

    void *dfs_stack_memory = NULL;
    void *temp_vertex_of_dfn = NULL;
    void *temp_dfs_parent = NULL;
    void *temp_postorder = NULL;
    status = graph_allocate_array(
        graph->allocator,
        (graph_array_spec){.element_count = vertex_count,
                           .element_size = sizeof(graph_dfs_frame),
                           .alignment = alignof(graph_dfs_frame)},
        &dfs_stack_memory);
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &temp_vertex_of_dfn);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &temp_dfs_parent);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = vertex_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &temp_postorder);
    }
    if (status != SXML_STATUS_OK) {
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = temp_postorder,
                              .element_count = vertex_count,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = temp_dfs_parent,
                              .element_count = vertex_count + 1U,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = temp_vertex_of_dfn,
                              .element_count = vertex_count + 1U,
                              .element_size = sizeof(uint32_t),
                              .alignment = alignof(uint32_t)});
        graph_deallocate_array(
            graph->allocator,
            (graph_free_spec){.memory = dfs_stack_memory,
                              .element_count = vertex_count,
                              .element_size = sizeof(graph_dfs_frame),
                              .alignment = alignof(graph_dfs_frame)});
        graph_lt_workspace_release(graph->allocator, &workspace);
        return status;
    }

    graph_dfs_frame *dfs_stack = dfs_stack_memory;
    uint32_t *raw_vertex_of_dfn = temp_vertex_of_dfn;
    uint32_t *raw_dfs_parent = temp_dfs_parent;
    uint32_t *postorder = temp_postorder;

    /* Step 1: iterative DFS from entry_vertex to assign 1-based DFS numbers
       and record postorder simultaneously. */
    uint32_t reachable_count = 1U;
    size_t reachable_edge_count = 0;
    size_t postorder_count = 0;
    workspace.dfn_of_vertex[entry_vertex] = 1U;
    raw_vertex_of_dfn[1U] = entry_vertex;
    raw_dfs_parent[1U] = 0;
    size_t dfs_depth = 1U;
    dfs_stack[0] = (graph_dfs_frame){
        .vertex_index = entry_vertex,
        .next_edge = graph->offsets[entry_vertex],
    };
    uint64_t step_pending = 1U;
    while (dfs_depth > 0) {
        graph_dfs_frame *frame = &dfs_stack[dfs_depth - 1U];
        const uint32_t current = frame->vertex_index;
        const uint32_t end_edge = graph->offsets[current + 1U];
        step_pending += 1U;
        if (step_pending >= SXML_GRAPH_STEP_BATCH) {
            status = graph_charge_steps(graph, step_pending);
            if (status != SXML_STATUS_OK) {
                break;
            }
            step_pending = 0;
        }
        if (frame->next_edge < end_edge) {
            const uint32_t neighbor = graph->targets[frame->next_edge];
            frame->next_edge += 1U;
            reachable_edge_count += 1U;
            if (workspace.dfn_of_vertex[neighbor] == 0) {
                reachable_count += 1U;
                workspace.dfn_of_vertex[neighbor] = reachable_count;
                raw_vertex_of_dfn[reachable_count] = neighbor;
                raw_dfs_parent[reachable_count] =
                    workspace.dfn_of_vertex[current];
                dfs_stack[dfs_depth] = (graph_dfs_frame){
                    .vertex_index = neighbor,
                    .next_edge = graph->offsets[neighbor],
                };
                dfs_depth += 1U;
            }
        } else {
            dfs_depth -= 1U;
            postorder[postorder_count] = current;
            postorder_count += 1U;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = graph_charge_steps(graph, step_pending);
    }

    workspace.reachable_count = reachable_count;
    workspace.reachable_edge_count = reachable_edge_count;

    /* Shrink vertex_of_dfn and dfs_parent to reachable_count + 1 so
       deallocation sizes stay exact. */
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = workspace.reachable_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
        if (status == SXML_STATUS_OK) {
            workspace.vertex_of_dfn = memory;
            memcpy(workspace.vertex_of_dfn, raw_vertex_of_dfn,
                   (workspace.reachable_count + 1U) * sizeof(uint32_t));
        }
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = workspace.reachable_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
        if (status == SXML_STATUS_OK) {
            workspace.dfs_parent = memory;
            memcpy(workspace.dfs_parent, raw_dfs_parent,
                   (workspace.reachable_count + 1U) * sizeof(uint32_t));
        }
    }

    /* Allocate output rpo_vertices and immediate_dominators early. */
    sxml_graph_dominator_tree tree = {.reachable_count =
                                          workspace.reachable_count};
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = workspace.reachable_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
        if (status == SXML_STATUS_OK) {
            tree.rpo_vertices = memory;
            for (size_t rpo_index = 0; rpo_index < workspace.reachable_count;
                 rpo_index += 1) {
                tree.rpo_vertices[rpo_index] =
                    postorder[workspace.reachable_count - 1U - rpo_index];
            }
        }
    }

    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = postorder,
                          .element_count = vertex_count,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = raw_dfs_parent,
                          .element_count = vertex_count + 1U,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = raw_vertex_of_dfn,
                          .element_count = vertex_count + 1U,
                          .element_size = sizeof(uint32_t),
                          .alignment = alignof(uint32_t)});
    graph_deallocate_array(
        graph->allocator,
        (graph_free_spec){.memory = dfs_stack,
                          .element_count = vertex_count,
                          .element_size = sizeof(graph_dfs_frame),
                          .alignment = alignof(graph_dfs_frame)});

    if (status == SXML_STATUS_OK) {
        status = graph_lt_allocate_tables(graph->allocator, &workspace);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = workspace.reachable_count,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &memory);
        if (status == SXML_STATUS_OK) {
            tree.immediate_dominators = memory;
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_graph_dominator_tree_release(graph->allocator, &tree);
        graph_lt_workspace_release(graph->allocator, &workspace);
        return status;
    }

    for (size_t rpo_index = 0; rpo_index < workspace.reachable_count;
         rpo_index += 1) {
        const uint32_t vertex_index = tree.rpo_vertices[rpo_index];
        workspace.rpo_of_dfn[workspace.dfn_of_vertex[vertex_index]] =
            (uint32_t)rpo_index;
    }

    /* Step 2: build reachable-only predecessor lists in 1-based DFS space. */
    memset(workspace.pred_offsets, 0,
           (workspace.reachable_count + 2U) * sizeof(uint32_t));
    for (uint32_t source_dfn = 1U; source_dfn <= reachable_count;
         source_dfn += 1U) {
        const uint32_t source_vertex = workspace.vertex_of_dfn[source_dfn];
        const uint32_t begin_edge = graph->offsets[source_vertex];
        const uint32_t end_edge = graph->offsets[source_vertex + 1U];
        for (uint32_t edge_index = begin_edge; edge_index < end_edge;
             edge_index += 1U) {
            const uint32_t target_dfn =
                workspace.dfn_of_vertex[graph->targets[edge_index]];
            workspace.pred_offsets[target_dfn + 1U] += 1U;
        }
    }
    for (uint32_t dfn_index = 1U; dfn_index <= reachable_count;
         dfn_index += 1U) {
        workspace.pred_offsets[dfn_index + 1U] +=
            workspace.pred_offsets[dfn_index];
        workspace.scratch_cursors[dfn_index] = workspace.pred_offsets[dfn_index];
    }
    for (uint32_t source_dfn = 1U; source_dfn <= reachable_count;
         source_dfn += 1U) {
        const uint32_t source_vertex = workspace.vertex_of_dfn[source_dfn];
        const uint32_t begin_edge = graph->offsets[source_vertex];
        const uint32_t end_edge = graph->offsets[source_vertex + 1U];
        for (uint32_t edge_index = begin_edge; edge_index < end_edge;
             edge_index += 1U) {
            const uint32_t target_dfn =
                workspace.dfn_of_vertex[graph->targets[edge_index]];
            workspace.pred_targets[workspace.scratch_cursors[target_dfn]] =
                source_dfn;
            workspace.scratch_cursors[target_dfn] += 1U;
        }
    }

    /* Step 3: Lengauer-Tarjan semidominators and immediate dominators. */
    for (uint32_t dfn_index = 0; dfn_index <= reachable_count;
         dfn_index += 1U) {
        workspace.semi[dfn_index] = dfn_index;
        workspace.ancestor[dfn_index] = 0;
        workspace.label[dfn_index] = dfn_index;
        workspace.idom_dfn[dfn_index] = 0;
        workspace.bucket_head[dfn_index] = 0;
        workspace.bucket_next[dfn_index] = 0;
    }

    step_pending = (uint64_t)reachable_count + 1U;
    for (uint32_t current_dfn = reachable_count; current_dfn >= 2U;
         current_dfn -= 1U) {
        const uint32_t begin_pred = workspace.pred_offsets[current_dfn];
        const uint32_t end_pred = workspace.pred_offsets[current_dfn + 1U];
        step_pending += (uint64_t)(end_pred - begin_pred) + 1U;
        if (step_pending >= SXML_GRAPH_STEP_BATCH) {
            status = graph_charge_steps(graph, step_pending);
            if (status != SXML_STATUS_OK) {
                break;
            }
            step_pending = 0;
        }
        for (uint32_t pred_index = begin_pred; pred_index < end_pred;
             pred_index += 1U) {
            const uint32_t pred_dfn = workspace.pred_targets[pred_index];
            const uint32_t evaluated = graph_lt_eval(&workspace, pred_dfn);
            if (workspace.semi[evaluated] < workspace.semi[current_dfn]) {
                workspace.semi[current_dfn] = workspace.semi[evaluated];
            }
        }
        const uint32_t semi_dfn = workspace.semi[current_dfn];
        workspace.bucket_next[current_dfn] = workspace.bucket_head[semi_dfn];
        workspace.bucket_head[semi_dfn] = current_dfn;
        const uint32_t parent_dfn = workspace.dfs_parent[current_dfn];
        workspace.ancestor[current_dfn] = parent_dfn;

        uint32_t bucket_vertex = workspace.bucket_head[parent_dfn];
        workspace.bucket_head[parent_dfn] = 0;
        while (bucket_vertex != 0) {
            const uint32_t next_bucket = workspace.bucket_next[bucket_vertex];
            const uint32_t evaluated = graph_lt_eval(&workspace, bucket_vertex);
            workspace.idom_dfn[bucket_vertex] =
                workspace.semi[evaluated] < workspace.semi[bucket_vertex]
                    ? evaluated
                    : parent_dfn;
            bucket_vertex = next_bucket;
        }
    }
    if (status == SXML_STATUS_OK) {
        for (uint32_t current_dfn = 2U; current_dfn <= reachable_count;
             current_dfn += 1U) {
            if (workspace.idom_dfn[current_dfn] !=
                workspace.semi[current_dfn]) {
                workspace.idom_dfn[current_dfn] =
                    workspace.idom_dfn[workspace.idom_dfn[current_dfn]];
            }
        }
        workspace.idom_dfn[1U] = 0;
        status = graph_charge_steps(graph, step_pending);
    }

    /* Step 4: populate immediate_dominators and dominator-tree children CSR
       in RPO order. */
    if (status == SXML_STATUS_OK) {
        for (size_t rpo_index = 0; rpo_index < workspace.reachable_count;
             rpo_index += 1) {
            const uint32_t vertex_index = tree.rpo_vertices[rpo_index];
            const uint32_t current_dfn = workspace.dfn_of_vertex[vertex_index];
            const uint32_t dominator_dfn = workspace.idom_dfn[current_dfn];
            tree.immediate_dominators[rpo_index] =
                dominator_dfn == 0 ? UINT32_MAX
                                   : workspace.vertex_of_dfn[dominator_dfn];
        }
        const size_t child_edge_count =
            workspace.reachable_count > 0 ? workspace.reachable_count - 1U : 0;
        void *child_offsets_memory = NULL;
        void *child_targets_memory = NULL;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = workspace.reachable_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &child_offsets_memory);
        if (status == SXML_STATUS_OK) {
            status = graph_allocate_array(
                graph->allocator,
                (graph_array_spec){.element_count = child_edge_count,
                                   .element_size = sizeof(uint32_t),
                                   .alignment = alignof(uint32_t)},
                &child_targets_memory);
        }
        if (status != SXML_STATUS_OK) {
            graph_deallocate_array(
                graph->allocator,
                (graph_free_spec){.memory = child_targets_memory,
                                  .element_count = child_edge_count,
                                  .element_size = sizeof(uint32_t),
                                  .alignment = alignof(uint32_t)});
            graph_deallocate_array(
                graph->allocator,
                (graph_free_spec){
                    .memory = child_offsets_memory,
                    .element_count = workspace.reachable_count + 1U,
                    .element_size = sizeof(uint32_t),
                    .alignment = alignof(uint32_t)});
        } else {
            uint32_t *child_offsets = child_offsets_memory;
            uint32_t *child_targets = child_targets_memory;
            memset(child_offsets, 0,
                   (workspace.reachable_count + 1U) * sizeof(uint32_t));
            for (size_t rpo_index = 1U; rpo_index < workspace.reachable_count;
                 rpo_index += 1) {
                const uint32_t vertex_index = tree.rpo_vertices[rpo_index];
                const uint32_t dominator_dfn =
                    workspace.idom_dfn[workspace.dfn_of_vertex[vertex_index]];
                const uint32_t parent_rpo = workspace.rpo_of_dfn[dominator_dfn];
                child_offsets[parent_rpo + 1U] += 1U;
            }
            for (size_t rpo_index = 0; rpo_index < workspace.reachable_count;
                 rpo_index += 1) {
                child_offsets[rpo_index + 1U] += child_offsets[rpo_index];
                workspace.scratch_cursors[rpo_index] = child_offsets[rpo_index];
            }
            for (size_t rpo_index = 1U; rpo_index < workspace.reachable_count;
                 rpo_index += 1) {
                const uint32_t vertex_index = tree.rpo_vertices[rpo_index];
                const uint32_t dominator_dfn =
                    workspace.idom_dfn[workspace.dfn_of_vertex[vertex_index]];
                const uint32_t parent_rpo = workspace.rpo_of_dfn[dominator_dfn];
                child_targets[workspace.scratch_cursors[parent_rpo]] =
                    vertex_index;
                workspace.scratch_cursors[parent_rpo] += 1U;
            }
            tree.children = (sxml_graph_csr){
                .offsets = child_offsets,
                .targets = child_targets,
                .vertex_count = workspace.reachable_count,
                .edge_count = child_edge_count,
            };
        }
    }

    /* Step 5: Cytron et al. dominance frontiers CSR in RPO order. */
    if (status == SXML_STATUS_OK) {
        void *frontier_offsets_memory = NULL;
        status = graph_allocate_array(
            graph->allocator,
            (graph_array_spec){.element_count = workspace.reachable_count + 1U,
                               .element_size = sizeof(uint32_t),
                               .alignment = alignof(uint32_t)},
            &frontier_offsets_memory);
        if (status == SXML_STATUS_OK) {
            uint32_t *frontier_offsets = frontier_offsets_memory;
            memset(frontier_offsets, 0,
                   (workspace.reachable_count + 1U) * sizeof(uint32_t));
            for (size_t rpo_index = 0; rpo_index < workspace.reachable_count;
                 rpo_index += 1) {
                workspace.frontier_stamps[rpo_index] = UINT32_MAX;
            }
            step_pending = 1U;
            for (size_t target_rpo = 0;
                 status == SXML_STATUS_OK &&
                 target_rpo < workspace.reachable_count;
                 target_rpo += 1) {
                const uint32_t target_dfn =
                    workspace.dfn_of_vertex[tree.rpo_vertices[target_rpo]];
                const uint32_t target_idom = workspace.idom_dfn[target_dfn];
                const uint32_t begin_pred = workspace.pred_offsets[target_dfn];
                const uint32_t end_pred =
                    workspace.pred_offsets[target_dfn + 1U];
                for (uint32_t pred_index = begin_pred; pred_index < end_pred;
                     pred_index += 1U) {
                    uint32_t runner_dfn = workspace.pred_targets[pred_index];
                    while (runner_dfn != 0 && runner_dfn != target_idom) {
                        step_pending += 1U;
                        if (step_pending >= SXML_GRAPH_STEP_BATCH) {
                            status = graph_charge_steps(graph, step_pending);
                            if (status != SXML_STATUS_OK) {
                                break;
                            }
                            step_pending = 0;
                        }
                        const uint32_t runner_rpo =
                            workspace.rpo_of_dfn[runner_dfn];
                        if (workspace.frontier_stamps[runner_rpo] !=
                            (uint32_t)target_rpo) {
                            workspace.frontier_stamps[runner_rpo] =
                                (uint32_t)target_rpo;
                            frontier_offsets[runner_rpo + 1U] += 1U;
                        }
                        runner_dfn = workspace.idom_dfn[runner_dfn];
                    }
                    if (status != SXML_STATUS_OK) {
                        break;
                    }
                }
            }
            if (status == SXML_STATUS_OK) {
                status = graph_charge_steps(graph, step_pending);
            }

            size_t frontier_edge_count = 0;
            if (status == SXML_STATUS_OK) {
                for (size_t rpo_index = 0;
                     rpo_index < workspace.reachable_count; rpo_index += 1) {
                    frontier_offsets[rpo_index + 1U] +=
                        frontier_offsets[rpo_index];
                    workspace.scratch_cursors[rpo_index] =
                        frontier_offsets[rpo_index];
                }
                frontier_edge_count =
                    frontier_offsets[workspace.reachable_count];
            }

            void *frontier_targets_memory = NULL;
            if (status == SXML_STATUS_OK) {
                status = graph_allocate_array(
                    graph->allocator,
                    (graph_array_spec){.element_count = frontier_edge_count,
                                       .element_size = sizeof(uint32_t),
                                       .alignment = alignof(uint32_t)},
                    &frontier_targets_memory);
            }
            if (status == SXML_STATUS_OK) {
                uint32_t *frontier_targets = frontier_targets_memory;
                for (size_t rpo_index = 0;
                     rpo_index < workspace.reachable_count; rpo_index += 1) {
                    workspace.frontier_stamps[rpo_index] = UINT32_MAX;
                }
                for (size_t target_rpo = 0;
                     target_rpo < workspace.reachable_count; target_rpo += 1) {
                    const uint32_t target_vertex =
                        tree.rpo_vertices[target_rpo];
                    const uint32_t target_dfn =
                        workspace.dfn_of_vertex[target_vertex];
                    const uint32_t target_idom = workspace.idom_dfn[target_dfn];
                    const uint32_t begin_pred =
                        workspace.pred_offsets[target_dfn];
                    const uint32_t end_pred =
                        workspace.pred_offsets[target_dfn + 1U];
                    for (uint32_t pred_index = begin_pred;
                         pred_index < end_pred; pred_index += 1U) {
                        uint32_t runner_dfn =
                            workspace.pred_targets[pred_index];
                        while (runner_dfn != 0 && runner_dfn != target_idom) {
                            const uint32_t runner_rpo =
                                workspace.rpo_of_dfn[runner_dfn];
                            if (workspace.frontier_stamps[runner_rpo] !=
                                (uint32_t)target_rpo) {
                                workspace.frontier_stamps[runner_rpo] =
                                    (uint32_t)target_rpo;
                                frontier_targets
                                    [workspace.scratch_cursors[runner_rpo]] =
                                        target_vertex;
                                workspace.scratch_cursors[runner_rpo] += 1U;
                            }
                            runner_dfn = workspace.idom_dfn[runner_dfn];
                        }
                    }
                }
                tree.frontiers = (sxml_graph_csr){
                    .offsets = frontier_offsets,
                    .targets = frontier_targets,
                    .vertex_count = workspace.reachable_count,
                    .edge_count = frontier_edge_count,
                };
            } else {
                graph_deallocate_array(
                    graph->allocator,
                    (graph_free_spec){
                        .memory = frontier_offsets_memory,
                        .element_count = workspace.reachable_count + 1U,
                        .element_size = sizeof(uint32_t),
                        .alignment = alignof(uint32_t)});
            }
        }
    }

    graph_lt_workspace_release(graph->allocator, &workspace);
    if (status != SXML_STATUS_OK) {
        sxml_graph_dominator_tree_release(graph->allocator, &tree);
        return status;
    }
    *output = tree;
    return SXML_STATUS_OK;
}
