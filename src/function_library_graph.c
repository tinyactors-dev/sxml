/*
 * The graph:* extension module in urn:sxml:graph (D338): graph:transpose,
 * graph:reachable, graph:topological-sort, graph:scc, graph:dominators,
 * graph:dominates, graph:shortest-path, and graph:fixpoint.
 *
 * Served only when the processor configuration names sxml_graph_feature()
 * (included in sxml_all_optional_features(), D272); without the feature
 * the functions are absent (XPST0017). Not a registered core library part
 * (D191).
 */
#include "evaluator_internal.h"
#include "function_library_core_internal.h"
#include "graph_internal.h"
#include "memory_internal.h"
#include "optional_feature_internal.h"
#include "sxml/name.h"
#include "sxml/processor.h"
#include "sxml/string.h"
#include "xdm_internal.h"
#include "xdm_map_internal.h"

#include <stdalign.h>
#include <string.h>

/* --------------------------------------------------------------- Errors */

typedef struct graph_error_text {
    sxml_byte_view local_name;
    sxml_byte_view description;
} graph_error_text;

static sxml_status graph_report_error(const sxml_function_call *call,
                                      graph_error_text error_text) {
    if (call->error_record != NULL) {
        *call->error_record = (sxml_error_record){
            .code =
                {.namespace_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:sxml:graph"),
                 .local_name = error_text.local_name,
                 .namespace_prefix = SXML_BYTE_VIEW_FROM_LITERAL("graph")},
            .value = NULL,
            .diagnostic = {.description = error_text.description,
                           .location = {.source_name = {.bytes = NULL,
                                                        .byte_count = 0},
                                        .line_number = 0,
                                        .column_number = 0,
                                        .byte_offset = 0}}};
    }
    return SXML_STATUS_DYNAMIC_ERROR;
}

static sxml_status graph_report_engine_error(const sxml_function_call *call,
                                             sxml_graph_error graph_error) {
    if (graph_error == SXML_GRAPH_ERROR_CYCLE) {
        return graph_report_error(
            call,
            (graph_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("cycle"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "The graph contains a directed cycle")});
    }
    if (graph_error == SXML_GRAPH_ERROR_INVALID_GRAPH) {
        return graph_report_error(
            call,
            (graph_error_text){
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-graph"),
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Each adjacency value must be a sequence or single array "
                    "of atomic vertex keys")});
    }
    return SXML_STATUS_DYNAMIC_ERROR;
}

static sxml_status graph_report_invalid_option(const sxml_function_call *call,
                                               sxml_byte_view description) {
    return graph_report_error(
        call, (graph_error_text){
                  .local_name = SXML_BYTE_VIEW_FROM_LITERAL("invalid-option"),
                  .description = description});
}

static sxml_status graph_report_limit_exceeded(const sxml_function_call *call) {
    return graph_report_error(
        call,
        (graph_error_text){
            .local_name = SXML_BYTE_VIEW_FROM_LITERAL("limit-exceeded"),
            .description = SXML_BYTE_VIEW_FROM_LITERAL(
                "graph:fixpoint exceeded the max-iterations limit")});
}

/* ----------------------------------------------------- Common helpers */

static sxml_allocator graph_call_allocator(const sxml_function_call *call) {
    if (call->dynamic_context != NULL) {
        return call->dynamic_context->allocator;
    }
    return sxml_default_allocator();
}

static sxml_status graph_charge_call_steps(void *state, uint64_t step_count) {
    return sxml_function_library_charge_steps(state, step_count);
}

static const sxml_graph_meter_operations graph_call_meter_operations = {
    .charge = graph_charge_call_steps,
};

static sxml_graph_meter graph_call_meter(const sxml_function_call *call) {
    return (sxml_graph_meter){
        .state = (void *)(uintptr_t)call,
        .operations = &graph_call_meter_operations,
    };
}

static sxml_sequence graph_call_argument(const sxml_function_call *call,
                                         size_t argument_index) {
    if (argument_index >= call->arguments.sequence_count) {
        return sxml_sequence_empty();
    }
    return call->arguments.sequences[argument_index];
}

static sxml_status graph_make_string_item(sxml_item_heap *item_heap,
                                          sxml_byte_view utf8,
                                          sxml_item *item_out) {
    sxml_sequence sequence = sxml_sequence_empty();
    const sxml_status status =
        sxml_function_library_make_string(item_heap, utf8, &sequence);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *item_out = sequence.content;
    return SXML_STATUS_OK;
}

static sxml_status graph_build_from_call(const sxml_function_call *call,
                                         sxml_item map_item,
                                         sxml_graph *graph) {
    sxml_graph_error graph_error = SXML_GRAPH_ERROR_NONE;
    const sxml_status status = sxml_graph_build(
        &(sxml_graph_build_request){
            .allocator = graph_call_allocator(call),
            .meter = graph_call_meter(call),
            .map_item = map_item,
            .error_record = call->error_record,
            .graph_error = &graph_error,
        },
        graph);
    if (status != SXML_STATUS_OK) {
        if (graph_error != SXML_GRAPH_ERROR_NONE) {
            return graph_report_engine_error(call, graph_error);
        }
        return status;
    }
    return SXML_STATUS_OK;
}

typedef struct graph_vertex_slice {
    const sxml_graph *graph;
    const uint32_t *indices;
    size_t count;
} graph_vertex_slice;

static sxml_status graph_make_vertex_sequence(const sxml_function_call *call,
                                              graph_vertex_slice slice,
                                              sxml_sequence *result) {
    if (slice.count == 0) {
        *result = sxml_sequence_empty();
        return SXML_STATUS_OK;
    }
    if (slice.count == 1U) {
        const sxml_item single_item = slice.graph->vertices[slice.indices[0]];
        sxml_item_retain(single_item);
        *result = sxml_sequence_from_item(single_item);
        return SXML_STATUS_OK;
    }
    const sxml_allocator allocator = slice.graph->allocator;
    void *items_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){
            .byte_count = slice.count * sizeof(sxml_item),
            .alignment = alignof(sxml_item)},
        &items_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item *items = items_memory;
    for (size_t position = 0; position < slice.count; position += 1) {
        items[position] = slice.graph->vertices[slice.indices[position]];
    }
    status = sxml_sequence_make_vector(
        call->item_heap,
        (sxml_item_view){.items = items, .item_count = slice.count}, result);
    sxml_allocator_release(allocator, items);
    return status;
}

typedef struct graph_intern_request {
    const sxml_function_call *call;
    sxml_sequence vertex_sequence;
} graph_intern_request;

static sxml_status graph_intern_sequence_vertices(
    sxml_graph *graph, const graph_intern_request *request,
    sxml_graph_vertex_list *output) {
    *output = (sxml_graph_vertex_list){0};
    sxml_sequence_iterator iterator =
        sxml_sequence_iterator_start(request->vertex_sequence);
    size_t capacity = 0;
    size_t count = 0;
    uint32_t *indices = NULL;
    for (;;) {
        sxml_iteration_step step = {.has_item = false};
        sxml_status status = sxml_sequence_iterator_next(
            &iterator, request->call->error_record, &step);
        if (status != SXML_STATUS_OK) {
            sxml_graph_vertex_list_release(
                graph->allocator,
                &(sxml_graph_vertex_list){.vertices = indices,
                                          .vertex_count = count,
                                          .vertex_capacity = capacity});
            return status;
        }
        if (!step.has_item) {
            break;
        }
        uint32_t vertex_index = 0;
        status = sxml_graph_intern_isolated_vertex(graph, step.item,
                                                   &vertex_index);
        if (status != SXML_STATUS_OK) {
            sxml_graph_vertex_list_release(
                graph->allocator,
                &(sxml_graph_vertex_list){.vertices = indices,
                                          .vertex_count = count,
                                          .vertex_capacity = capacity});
            return status;
        }
        if (count == capacity) {
            const size_t new_capacity = capacity == 0 ? 8U : capacity * 2U;
            void *memory = NULL;
            status = sxml_allocator_allocate(
                graph->allocator,
                (sxml_allocation_request){
                    .byte_count = new_capacity * sizeof(uint32_t),
                    .alignment = alignof(uint32_t)},
                &memory);
            if (status != SXML_STATUS_OK) {
                sxml_graph_vertex_list_release(
                    graph->allocator,
                    &(sxml_graph_vertex_list){.vertices = indices,
                                              .vertex_count = count,
                                              .vertex_capacity = capacity});
                return status;
            }
            uint32_t *grown = memory;
            if (count > 0) {
                memcpy(grown, indices, count * sizeof(uint32_t));
            }
            if (indices != NULL) {
                sxml_allocator_release(graph->allocator, indices);
            }
            indices = grown;
            capacity = new_capacity;
        }
        indices[count] = vertex_index;
        count += 1U;
    }
    *output = (sxml_graph_vertex_list){
        .vertices = indices,
        .vertex_count = count,
        .vertex_capacity = capacity,
    };
    return SXML_STATUS_OK;
}

typedef struct graph_map_build_spec {
    const sxml_graph *graph;
    const uint32_t *key_vertices;
    size_t entry_count;
    const sxml_graph_csr *csr;
} graph_map_build_spec;

static sxml_status graph_build_csr_map(const sxml_function_call *call,
                                       const graph_map_build_spec *spec,
                                       sxml_item *map_out) {
    if (spec->entry_count == 0) {
        return sxml_map_make(
            call->item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = NULL, .map_entry_count = 0},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
            map_out);
    }
    const sxml_allocator allocator = spec->graph->allocator;
    void *entries_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){
            .byte_count = spec->entry_count * sizeof(sxml_map_entry),
            .alignment = alignof(sxml_map_entry)},
        &entries_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_entry *entries = entries_memory;
    size_t built_count = 0;
    for (size_t row_index = 0; row_index < spec->entry_count; row_index += 1) {
        const uint32_t key_vertex =
            spec->key_vertices != NULL ? spec->key_vertices[row_index]
                                       : (uint32_t)row_index;
        const uint32_t begin_edge = spec->csr->offsets[row_index];
        const uint32_t end_edge = spec->csr->offsets[row_index + 1U];
        sxml_sequence value_sequence = sxml_sequence_empty();
        status = graph_make_vertex_sequence(
            call,
            (graph_vertex_slice){.graph = spec->graph,
                                 .indices = spec->csr->targets + begin_edge,
                                 .count = (size_t)(end_edge - begin_edge)},
            &value_sequence);
        if (status != SXML_STATUS_OK) {
            break;
        }
        entries[row_index] = (sxml_map_entry){
            .key = spec->graph->vertices[key_vertex],
            .value = value_sequence,
        };
        built_count += 1U;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_map_make(
            call->item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = entries,
                                .map_entry_count = spec->entry_count},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
            map_out);
    }
    for (size_t entry_index = 0; entry_index < built_count; entry_index += 1) {
        sxml_sequence_release(entries[entry_index].value);
    }
    sxml_allocator_release(allocator, entries);
    return status;
}

/* ----------------------------------------------------- graph:transpose */

static sxml_status call_transpose(const sxml_function_call *call,
                                  sxml_sequence *result) {
    sxml_graph graph;
    sxml_status status =
        graph_build_from_call(call, call->arguments.sequences[0].content, &graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_graph_csr predecessors = {0};
    status = sxml_graph_build_predecessors(&graph, &predecessors);
    sxml_item result_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    if (status == SXML_STATUS_OK) {
        status = graph_build_csr_map(
            call,
            &(graph_map_build_spec){.graph = &graph,
                                    .key_vertices = NULL,
                                    .entry_count = graph.vertex_count,
                                    .csr = &predecessors},
            &result_map);
    }
    sxml_graph_csr_release(graph.allocator, &predecessors);
    sxml_graph_release(&graph);
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(result_map);
    }
    return status;
}

/* ----------------------------------------------------- graph:reachable */

enum {
    SXML_GRAPH_REACHABLE_OPTION_ORDER = 0,
    SXML_GRAPH_REACHABLE_OPTION_INCLUDE_ROOTS,
    SXML_GRAPH_REACHABLE_OPTION_COUNT,
};

static const sxml_option_definition
    reachable_options[SXML_GRAPH_REACHABLE_OPTION_COUNT] = {
        SXML_FUNCTION_OPTION("order", SXML_TYPE_XS_STRING,
                             SXML_OCCURRENCE_EXACTLY_ONE),
        SXML_FUNCTION_OPTION("include-roots", SXML_TYPE_XS_BOOLEAN,
                             SXML_OCCURRENCE_EXACTLY_ONE),
};

static sxml_status call_reachable(const sxml_function_call *call,
                                  sxml_sequence *result) {
    sxml_option_values option_values = {0};
    sxml_status status = sxml_function_library_read_options(
        call,
        &(sxml_option_request){
            .argument_index = 2U,
            .definitions = {.definitions = reachable_options,
                            .definition_count = SXML_GRAPH_REACHABLE_OPTION_COUNT}},
        &option_values);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    sxml_graph_order order = SXML_GRAPH_ORDER_BFS;
    if (option_values.is_present[SXML_GRAPH_REACHABLE_OPTION_ORDER]) {
        sxml_atomic_datum datum = {.datum_kind = SXML_DATUM_KIND_BOOLEAN};
        status = sxml_atomic_item_get_datum(
            option_values.values[SXML_GRAPH_REACHABLE_OPTION_ORDER].content, &datum);
        if (status == SXML_STATUS_OK) {
            const sxml_byte_view order_text = datum.datum_details.string.utf8;
            if (sxml_byte_view_equals(order_text,
                                      SXML_BYTE_VIEW_FROM_LITERAL("bfs"))) {
                order = SXML_GRAPH_ORDER_BFS;
            } else if (sxml_byte_view_equals(
                           order_text,
                           SXML_BYTE_VIEW_FROM_LITERAL("preorder"))) {
                order = SXML_GRAPH_ORDER_PREORDER;
            } else if (sxml_byte_view_equals(
                           order_text,
                           SXML_BYTE_VIEW_FROM_LITERAL("postorder"))) {
                order = SXML_GRAPH_ORDER_POSTORDER;
            } else if (sxml_byte_view_equals(
                           order_text, SXML_BYTE_VIEW_FROM_LITERAL("rpo"))) {
                order = SXML_GRAPH_ORDER_RPO;
            } else {
                status = graph_report_invalid_option(
                    call,
                    SXML_BYTE_VIEW_FROM_LITERAL(
                        "graph:reachable order must be 'bfs', 'preorder', "
                        "'postorder', or 'rpo'"));
            }
        }
    }
    bool include_roots = true;
    if (status == SXML_STATUS_OK &&
        option_values.is_present[SXML_GRAPH_REACHABLE_OPTION_INCLUDE_ROOTS]) {
        sxml_atomic_datum datum = {.datum_kind = SXML_DATUM_KIND_BOOLEAN};
        status = sxml_atomic_item_get_datum(
            option_values.values[SXML_GRAPH_REACHABLE_OPTION_INCLUDE_ROOTS].content,
            &datum);
        if (status == SXML_STATUS_OK) {
            include_roots = datum.datum_details.boolean;
        }
    }
    sxml_function_library_release_options(&option_values);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    sxml_graph graph;
    status =
        graph_build_from_call(call, call->arguments.sequences[0].content, &graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_graph_vertex_list root_list = {0};
    status = graph_intern_sequence_vertices(
        &graph,
        &(graph_intern_request){.call = call,
                                .vertex_sequence = graph_call_argument(call, 1U)},
        &root_list);
    sxml_graph_vertex_list visited_list = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_graph_reachable(
            &graph,
            &(sxml_graph_reachable_request){.roots = root_list.vertices,
                                            .root_count = root_list.vertex_count,
                                            .order = order,
                                            .include_roots = include_roots},
            &visited_list);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_vertex_sequence(
            call,
            (graph_vertex_slice){.graph = &graph,
                                 .indices = visited_list.vertices,
                                 .count = visited_list.vertex_count},
            result);
    }
    sxml_graph_vertex_list_release(graph.allocator, &visited_list);
    sxml_graph_vertex_list_release(graph.allocator, &root_list);
    sxml_graph_release(&graph);
    return status;
}

/* ---------------------------------------------- graph:topological-sort */

static sxml_status call_topological_sort(const sxml_function_call *call,
                                         sxml_sequence *result) {
    sxml_graph graph;
    sxml_status status =
        graph_build_from_call(call, call->arguments.sequences[0].content, &graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_graph_vertex_list sorted = {0};
    sxml_graph_error graph_error = SXML_GRAPH_ERROR_NONE;
    status = sxml_graph_topological_sort(&graph, &sorted, &graph_error);
    if (status != SXML_STATUS_OK && graph_error != SXML_GRAPH_ERROR_NONE) {
        status = graph_report_engine_error(call, graph_error);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_vertex_sequence(
            call,
            (graph_vertex_slice){.graph = &graph,
                                 .indices = sorted.vertices,
                                 .count = sorted.vertex_count},
            result);
    }
    sxml_graph_vertex_list_release(graph.allocator, &sorted);
    sxml_graph_release(&graph);
    return status;
}

/* ----------------------------------------------------------- graph:scc */

static sxml_status call_scc(const sxml_function_call *call,
                            sxml_sequence *result) {
    sxml_graph graph;
    sxml_status status =
        graph_build_from_call(call, call->arguments.sequences[0].content, &graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_graph_components components = {0};
    status = sxml_graph_scc(&graph, &components);
    if (status == SXML_STATUS_OK && components.component_count == 0) {
        *result = sxml_sequence_empty();
    } else if (status == SXML_STATUS_OK) {
        void *arrays_memory = NULL;
        status = sxml_allocator_allocate(
            graph.allocator,
            (sxml_allocation_request){
                .byte_count = components.component_count * sizeof(sxml_item),
                .alignment = alignof(sxml_item)},
            &arrays_memory);
        if (status == SXML_STATUS_OK) {
            sxml_item *array_items = arrays_memory;
            size_t built_arrays = 0;
            for (size_t component_index = 0;
                 component_index < components.component_count;
                 component_index += 1) {
                const uint32_t begin = components.offsets[component_index];
                const uint32_t end = components.offsets[component_index + 1U];
                const size_t member_count = (size_t)(end - begin);
                void *members_memory = NULL;
                status = sxml_allocator_allocate(
                    graph.allocator,
                    (sxml_allocation_request){
                        .byte_count = member_count * sizeof(sxml_sequence),
                        .alignment = alignof(sxml_sequence)},
                    &members_memory);
                if (status != SXML_STATUS_OK) {
                    break;
                }
                sxml_sequence *members = members_memory;
                for (size_t member_index = 0; member_index < member_count;
                     member_index += 1) {
                    const sxml_item vertex =
                        graph.vertices[components.members[begin + member_index]];
                    members[member_index] = sxml_sequence_from_item(vertex);
                }
                status = sxml_array_make(
                    call->item_heap,
                    (sxml_sequence_view){.sequences = members,
                                         .sequence_count = member_count},
                    &array_items[component_index]);
                sxml_allocator_release(graph.allocator, members);
                if (status != SXML_STATUS_OK) {
                    break;
                }
                built_arrays += 1U;
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_sequence_make_vector(
                    call->item_heap,
                    (sxml_item_view){.items = array_items,
                                     .item_count = components.component_count},
                    result);
            }
            for (size_t item_index = 0; item_index < built_arrays;
                 item_index += 1) {
                sxml_item_release(array_items[item_index]);
            }
            sxml_allocator_release(graph.allocator, array_items);
        }
    }
    sxml_graph_components_release(graph.allocator, &components);
    sxml_graph_release(&graph);
    return status;
}

/* ---------------------------------------------------- graph:dominators */

typedef struct graph_idom_build_spec {
    const sxml_graph *graph;
    const sxml_graph_dominator_tree *tree;
} graph_idom_build_spec;

static sxml_status graph_build_idom_map(const sxml_function_call *call,
                                        graph_idom_build_spec spec,
                                        sxml_item *map_out) {
    void *entries_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        spec.graph->allocator,
        (sxml_allocation_request){
            .byte_count = spec.tree->reachable_count * sizeof(sxml_map_entry),
            .alignment = alignof(sxml_map_entry)},
        &entries_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_entry *entries = entries_memory;
    for (size_t rpo_index = 0; rpo_index < spec.tree->reachable_count;
         rpo_index += 1) {
        const uint32_t vertex_index = spec.tree->rpo_vertices[rpo_index];
        const uint32_t dominator = spec.tree->immediate_dominators[rpo_index];
        entries[rpo_index] = (sxml_map_entry){
            .key = spec.graph->vertices[vertex_index],
            .value =
                dominator == UINT32_MAX
                    ? sxml_sequence_empty()
                    : sxml_sequence_from_item(spec.graph->vertices[dominator]),
        };
    }
    status = sxml_map_make(
        call->item_heap,
        &(sxml_map_request){
            .map_entries = {.map_entries = entries,
                            .map_entry_count = spec.tree->reachable_count},
            .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
        map_out);
    sxml_allocator_release(spec.graph->allocator, entries);
    return status;
}

static sxml_status call_dominators(const sxml_function_call *call,
                                   sxml_sequence *result) {
    sxml_graph graph;
    sxml_status status =
        graph_build_from_call(call, call->arguments.sequences[0].content, &graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t entry_vertex = 0;
    status = sxml_graph_intern_isolated_vertex(
        &graph, call->arguments.sequences[1].content, &entry_vertex);
    sxml_graph_dominator_tree tree = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_graph_dominators(&graph, entry_vertex, &tree);
    }

    sxml_item idom_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_item children_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_item frontiers_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_sequence rpo_sequence = sxml_sequence_empty();
    sxml_item key_idom = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_item key_children = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_item key_frontiers = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_item key_rpo = {.representation = SXML_ITEM_REPRESENTATION_NONE};

    if (status == SXML_STATUS_OK) {
        status = graph_build_idom_map(
            call, (graph_idom_build_spec){.graph = &graph, .tree = &tree},
            &idom_map);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_build_csr_map(
            call,
            &(graph_map_build_spec){.graph = &graph,
                                    .key_vertices = tree.rpo_vertices,
                                    .entry_count = tree.reachable_count,
                                    .csr = &tree.children},
            &children_map);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_build_csr_map(
            call,
            &(graph_map_build_spec){.graph = &graph,
                                    .key_vertices = tree.rpo_vertices,
                                    .entry_count = tree.reachable_count,
                                    .csr = &tree.frontiers},
            &frontiers_map);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_vertex_sequence(
            call,
            (graph_vertex_slice){.graph = &graph,
                                 .indices = tree.rpo_vertices,
                                 .count = tree.reachable_count},
            &rpo_sequence);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_string_item(
            call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("idom"), &key_idom);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_string_item(
            call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("children"),
            &key_children);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_string_item(
            call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("frontiers"),
            &key_frontiers);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_string_item(
            call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("rpo"), &key_rpo);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_map_entry entries[4] = {
            {.key = key_idom, .value = sxml_sequence_from_item(idom_map)},
            {.key = key_children,
             .value = sxml_sequence_from_item(children_map)},
            {.key = key_frontiers,
             .value = sxml_sequence_from_item(frontiers_map)},
            {.key = key_rpo, .value = rpo_sequence},
        };
        sxml_item result_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
        status = sxml_map_make(
            call->item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = entries, .map_entry_count = 4U},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
            &result_map);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(result_map);
        }
    }

    sxml_item_release(key_rpo);
    sxml_item_release(key_frontiers);
    sxml_item_release(key_children);
    sxml_item_release(key_idom);
    sxml_sequence_release(rpo_sequence);
    sxml_item_release(frontiers_map);
    sxml_item_release(children_map);
    sxml_item_release(idom_map);
    sxml_graph_dominator_tree_release(graph.allocator, &tree);
    sxml_graph_release(&graph);
    return status;
}

/* ----------------------------------------------------- graph:dominates */

static sxml_status call_dominates(const sxml_function_call *call,
                                  sxml_sequence *result) {
    sxml_item idom_map = call->arguments.sequences[0].content;
    const sxml_item dominator_key = call->arguments.sequences[1].content;
    const sxml_item target_key = call->arguments.sequences[2].content;

    /* Accept either an idom map directly or the full map returned by
       graph:dominators (which stores the idom map under the key "idom"). */
    sxml_item idom_label = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_status status = graph_make_string_item(
        call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("idom"), &idom_label);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_lookup wrapper_lookup = {.is_found = false};
    status = sxml_map_find(idom_map, idom_label, &wrapper_lookup);
    sxml_item_release(idom_label);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (wrapper_lookup.is_found &&
        sxml_sequence_get_representation(wrapper_lookup.entry.value) ==
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_item_get_kind(wrapper_lookup.entry.value.content) ==
            SXML_ITEM_KIND_MAP) {
        idom_map = wrapper_lookup.entry.value.content;
    }

    size_t map_size = 0;
    status = sxml_map_get_size(idom_map, &map_size);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    sxml_map_lookup current_lookup = {.is_found = false};
    status = sxml_map_find(idom_map, target_key, &current_lookup);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!current_lookup.is_found) {
        *result = sxml_function_library_make_boolean(
            (sxml_boolean_result){.is_true = false});
        return SXML_STATUS_OK;
    }

    sxml_item current_vertex = target_key;
    for (size_t hop_count = 0; hop_count <= map_size; hop_count += 1) {
        status = sxml_function_library_charge_steps(call, 1U);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (sxml_atomic_item_is_atomic_equal(current_vertex, dominator_key)) {
            *result = sxml_function_library_make_boolean(
                (sxml_boolean_result){.is_true = true});
            return SXML_STATUS_OK;
        }
        sxml_sequence_iterator iterator =
            sxml_sequence_iterator_start(current_lookup.entry.value);
        sxml_iteration_step first_step = {.has_item = false};
        status = sxml_sequence_iterator_next(&iterator, call->error_record,
                                             &first_step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!first_step.has_item) {
            *result = sxml_function_library_make_boolean(
                (sxml_boolean_result){.is_true = false});
            return SXML_STATUS_OK;
        }
        sxml_iteration_step second_step = {.has_item = false};
        status = sxml_sequence_iterator_next(&iterator, call->error_record,
                                             &second_step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (second_step.has_item ||
            sxml_item_get_kind(first_step.item) != SXML_ITEM_KIND_ATOMIC) {
            return graph_report_engine_error(call,
                                             SXML_GRAPH_ERROR_INVALID_GRAPH);
        }
        current_vertex = first_step.item;
        current_lookup = (sxml_map_lookup){.is_found = false};
        status = sxml_map_find(idom_map, current_vertex, &current_lookup);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!current_lookup.is_found) {
            *result = sxml_function_library_make_boolean(
                (sxml_boolean_result){.is_true = sxml_atomic_item_is_atomic_equal(
                    current_vertex, dominator_key)});
            return SXML_STATUS_OK;
        }
    }
    return graph_report_engine_error(call, SXML_GRAPH_ERROR_CYCLE);
}

/* ------------------------------------------------- graph:shortest-path */

static sxml_status call_shortest_path(const sxml_function_call *call,
                                      sxml_sequence *result) {
    sxml_graph graph;
    sxml_status status =
        graph_build_from_call(call, call->arguments.sequences[0].content, &graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_graph_vertex_list from_list = {0};
    sxml_graph_vertex_list to_list = {0};
    sxml_graph_vertex_list path_list = {0};
    status = graph_intern_sequence_vertices(
        &graph,
        &(graph_intern_request){.call = call,
                                .vertex_sequence = graph_call_argument(call, 1U)},
        &from_list);
    if (status == SXML_STATUS_OK) {
        status = graph_intern_sequence_vertices(
            &graph,
            &(graph_intern_request){
                .call = call, .vertex_sequence = graph_call_argument(call, 2U)},
            &to_list);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_graph_shortest_path(
            &graph,
            &(sxml_graph_path_request){.from_vertices = from_list.vertices,
                                       .from_count = from_list.vertex_count,
                                       .to_vertices = to_list.vertices,
                                       .to_count = to_list.vertex_count},
            &path_list);
    }
    if (status == SXML_STATUS_OK) {
        status = graph_make_vertex_sequence(
            call,
            (graph_vertex_slice){.graph = &graph,
                                 .indices = path_list.vertices,
                                 .count = path_list.vertex_count},
            result);
    }
    sxml_graph_vertex_list_release(graph.allocator, &path_list);
    sxml_graph_vertex_list_release(graph.allocator, &to_list);
    sxml_graph_vertex_list_release(graph.allocator, &from_list);
    sxml_graph_release(&graph);
    return status;
}

/* ----------------------------------------------------- graph:fixpoint */

typedef enum fixpoint_phase {
    SXML_FIXPOINT_PHASE_INIT = 0,
    SXML_FIXPOINT_PHASE_AFTER_STEP,
    SXML_FIXPOINT_PHASE_AFTER_EQUAL,
} fixpoint_phase;

typedef struct fixpoint_state {
    sxml_allocator allocator;
    sxml_graph graph;
    sxml_graph_csr predecessors;
    uint32_t *ranks;
    uint32_t *worklist_heap;
    size_t worklist_count;
    uint8_t *in_worklist;
    sxml_sequence *values;
    size_t vertex_count;
    bool has_custom_equal;
    sxml_item equal_function;
    bool has_max_iterations;
    uint64_t max_iterations;
    uint64_t iteration_count;
    uint32_t current_vertex;
    fixpoint_phase phase;
    sxml_sequence candidate_value;
    sxml_sequence call_arguments[3];
} fixpoint_state;

static void fixpoint_release_call_arguments(fixpoint_state *state) {
    for (size_t argument_index = 0; argument_index < 3U; argument_index += 1) {
        sxml_sequence_release(state->call_arguments[argument_index]);
        state->call_arguments[argument_index] = sxml_sequence_empty();
    }
}

static void fixpoint_release_state(void *raw_state) {
    fixpoint_state *state = raw_state;
    if (state == NULL) {
        return;
    }
    fixpoint_release_call_arguments(state);
    sxml_sequence_release(state->candidate_value);
    state->candidate_value = sxml_sequence_empty();
    if (state->has_custom_equal) {
        sxml_item_release(state->equal_function);
        state->has_custom_equal = false;
    }
    if (state->values != NULL) {
        for (size_t vertex_index = 0; vertex_index < state->vertex_count;
             vertex_index += 1) {
            sxml_sequence_release(state->values[vertex_index]);
        }
        sxml_allocator_release(state->allocator, state->values);
        state->values = NULL;
    }
    if (state->in_worklist != NULL) {
        sxml_allocator_release(state->allocator, state->in_worklist);
        state->in_worklist = NULL;
    }
    if (state->worklist_heap != NULL) {
        sxml_allocator_release(state->allocator, state->worklist_heap);
        state->worklist_heap = NULL;
    }
    if (state->ranks != NULL) {
        sxml_allocator_release(state->allocator, state->ranks);
        state->ranks = NULL;
    }
    sxml_graph_csr_release(state->allocator, &state->predecessors);
    sxml_graph_release(&state->graph);
}

static void fixpoint_worklist_push(fixpoint_state *state,
                                   uint32_t vertex_index) {
    if (state->in_worklist[vertex_index] != 0) {
        return;
    }
    state->in_worklist[vertex_index] = 1U;
    size_t child = state->worklist_count;
    state->worklist_heap[child] = vertex_index;
    state->worklist_count += 1U;
    const uint32_t *ranks = state->ranks;
    while (child > 0) {
        const size_t parent = (child - 1U) / 2U;
        if (ranks[state->worklist_heap[parent]] <=
            ranks[state->worklist_heap[child]]) {
            break;
        }
        const uint32_t swapped = state->worklist_heap[parent];
        state->worklist_heap[parent] = state->worklist_heap[child];
        state->worklist_heap[child] = swapped;
        child = parent;
    }
}

static uint32_t fixpoint_worklist_pop(fixpoint_state *state) {
    const uint32_t minimum = state->worklist_heap[0];
    state->in_worklist[minimum] = 0;
    state->worklist_count -= 1U;
    if (state->worklist_count == 0) {
        return minimum;
    }
    state->worklist_heap[0] = state->worklist_heap[state->worklist_count];
    const uint32_t *ranks = state->ranks;
    size_t parent = 0;
    for (;;) {
        const size_t left_child = parent * 2U + 1U;
        if (left_child >= state->worklist_count) {
            break;
        }
        size_t smallest = left_child;
        const size_t right_child = left_child + 1U;
        if (right_child < state->worklist_count &&
            ranks[state->worklist_heap[right_child]] <
                ranks[state->worklist_heap[left_child]]) {
            smallest = right_child;
        }
        if (ranks[state->worklist_heap[parent]] <=
            ranks[state->worklist_heap[smallest]]) {
            break;
        }
        const uint32_t swapped = state->worklist_heap[parent];
        state->worklist_heap[parent] = state->worklist_heap[smallest];
        state->worklist_heap[smallest] = swapped;
        parent = smallest;
    }
    return minimum;
}

typedef struct fixpoint_options_parsed {
    bool has_seeds;
    sxml_sequence seeds_sequence;
} fixpoint_options_parsed;

static sxml_status fixpoint_read_options(const sxml_function_call *call,
                                         fixpoint_state *state,
                                         fixpoint_options_parsed *parsed) {
    *parsed = (fixpoint_options_parsed){.has_seeds = false,
                                        .seeds_sequence = sxml_sequence_empty()};
    const sxml_sequence options_argument = graph_call_argument(call, 3U);
    if (sxml_sequence_get_representation(options_argument) ==
        SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        return SXML_STATUS_OK;
    }
    const sxml_item options_map = options_argument.content;

    /* Option: equal (optional fn(item()*, item()*) as xs:boolean) */
    sxml_item key_item = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    sxml_status status = graph_make_string_item(
        call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("equal"), &key_item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_lookup lookup = {.is_found = false};
    status = sxml_map_find(options_map, key_item, &lookup);
    sxml_item_release(key_item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (lookup.is_found &&
        sxml_sequence_get_representation(lookup.entry.value) !=
            SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        if (sxml_sequence_get_representation(lookup.entry.value) !=
                SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
            sxml_item_get_kind(lookup.entry.value.content) !=
                SXML_ITEM_KIND_FUNCTION) {
            return graph_report_invalid_option(
                call, SXML_BYTE_VIEW_FROM_LITERAL(
                          "graph:fixpoint 'equal' option must be a function"));
        }
        sxml_item_retain(lookup.entry.value.content);
        state->equal_function = lookup.entry.value.content;
        state->has_custom_equal = true;
    }

    /* Option: max-iterations (optional non-negative xs:integer) */
    status = graph_make_string_item(
        call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("max-iterations"),
        &key_item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lookup = (sxml_map_lookup){.is_found = false};
    status = sxml_map_find(options_map, key_item, &lookup);
    sxml_item_release(key_item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (lookup.is_found &&
        sxml_sequence_get_representation(lookup.entry.value) !=
            SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        if (sxml_sequence_get_representation(lookup.entry.value) !=
                SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
            sxml_item_get_kind(lookup.entry.value.content) !=
                SXML_ITEM_KIND_ATOMIC) {
            return graph_report_invalid_option(
                call,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "graph:fixpoint 'max-iterations' must be a non-negative "
                    "integer"));
        }
        sxml_atomic_datum datum = {.datum_kind = SXML_DATUM_KIND_BOOLEAN};
        status = sxml_atomic_item_get_datum(lookup.entry.value.content, &datum);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (datum.datum_kind != SXML_DATUM_KIND_INTEGER ||
            datum.datum_details.integer < 0) {
            return graph_report_invalid_option(
                call,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "graph:fixpoint 'max-iterations' must be a non-negative "
                    "integer"));
        }
        state->has_max_iterations = true;
        state->max_iterations = (uint64_t)datum.datum_details.integer;
    }

    /* Option: seeds (optional sequence of atomic vertices) */
    status = graph_make_string_item(
        call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("seeds"), &key_item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    lookup = (sxml_map_lookup){.is_found = false};
    status = sxml_map_find(options_map, key_item, &lookup);
    sxml_item_release(key_item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (lookup.is_found) {
        parsed->has_seeds = true;
        parsed->seeds_sequence = lookup.entry.value;
    }
    return SXML_STATUS_OK;
}

static sxml_status fixpoint_initialize(const sxml_function_call *call,
                                       fixpoint_state *state) {
    state->allocator = graph_call_allocator(call);
    fixpoint_options_parsed options_parsed;
    sxml_status status = fixpoint_read_options(call, state, &options_parsed);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = graph_build_from_call(call, call->arguments.sequences[0].content,
                                   &state->graph);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    /* Intern any extra keys present in $initial so their entries persist. */
    const sxml_item initial_map = call->arguments.sequences[1].content;
    sxml_map_entry_cursor cursor;
    status = sxml_map_entry_cursor_start(initial_map, &cursor);
    while (status == SXML_STATUS_OK) {
        sxml_map_entry_step entry_step = {.has_entry = false};
        status = sxml_map_entry_cursor_next(&cursor, &entry_step);
        if (status != SXML_STATUS_OK || !entry_step.has_entry) {
            break;
        }
        uint32_t vertex_index = 0;
        status = sxml_graph_intern_isolated_vertex(
            &state->graph, entry_step.entry.key, &vertex_index);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }

    /* Intern explicit seeds (if provided) and validate atomic keys. */
    sxml_graph_vertex_list seed_list = {0};
    if (options_parsed.has_seeds) {
        sxml_sequence_iterator iterator =
            sxml_sequence_iterator_start(options_parsed.seeds_sequence);
        for (;;) {
            sxml_iteration_step item_step = {.has_item = false};
            status = sxml_sequence_iterator_next(&iterator, call->error_record,
                                                 &item_step);
            if (status != SXML_STATUS_OK || !item_step.has_item) {
                break;
            }
            if (sxml_item_get_kind(item_step.item) != SXML_ITEM_KIND_ATOMIC) {
                return graph_report_invalid_option(
                    call,
                    SXML_BYTE_VIEW_FROM_LITERAL(
                        "graph:fixpoint 'seeds' must contain atomic vertex "
                        "keys"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = graph_intern_sequence_vertices(
                &state->graph,
                &(graph_intern_request){
                    .call = call,
                    .vertex_sequence = options_parsed.seeds_sequence},
                &seed_list);
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_graph_vertex_list_release(state->allocator, &seed_list);
        return status;
    }

    state->vertex_count = state->graph.vertex_count;
    status = sxml_graph_build_predecessors(&state->graph, &state->predecessors);
    if (status == SXML_STATUS_OK && state->vertex_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            state->allocator,
            (sxml_allocation_request){
                .byte_count = state->vertex_count * sizeof(uint32_t),
                .alignment = alignof(uint32_t)},
            &memory);
        if (status == SXML_STATUS_OK) {
            state->ranks = memory;
            status = sxml_graph_compute_priority_ranks(
                &state->graph, &state->predecessors, state->ranks);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                state->allocator,
                (sxml_allocation_request){
                    .byte_count = state->vertex_count * sizeof(uint32_t),
                    .alignment = alignof(uint32_t)},
                &memory);
            if (status == SXML_STATUS_OK) {
                state->worklist_heap = memory;
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                state->allocator,
                (sxml_allocation_request){.byte_count = state->vertex_count,
                                          .alignment = alignof(uint8_t)},
                &memory);
            if (status == SXML_STATUS_OK) {
                state->in_worklist = memory;
                memset(state->in_worklist, 0, state->vertex_count);
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                state->allocator,
                (sxml_allocation_request){
                    .byte_count = state->vertex_count * sizeof(sxml_sequence),
                    .alignment = alignof(sxml_sequence)},
                &memory);
            if (status == SXML_STATUS_OK) {
                state->values = memory;
                for (size_t vertex_index = 0;
                     vertex_index < state->vertex_count; vertex_index += 1) {
                    state->values[vertex_index] = sxml_sequence_empty();
                }
            }
        }
    }

    if (status == SXML_STATUS_OK && state->vertex_count > 0) {
        /* Copy initial values from $initial into flat C array. */
        status = sxml_map_entry_cursor_start(initial_map, &cursor);
        while (status == SXML_STATUS_OK) {
            sxml_map_entry_step entry_step = {.has_entry = false};
            status = sxml_map_entry_cursor_next(&cursor, &entry_step);
            if (status != SXML_STATUS_OK || !entry_step.has_entry) {
                break;
            }
            sxml_graph_vertex_lookup lookup;
            sxml_graph_find_vertex(&state->graph, entry_step.entry.key,
                                   &lookup);
            if (lookup.is_found) {
                sxml_sequence_release(state->values[lookup.vertex_index]);
                sxml_sequence_retain(entry_step.entry.value);
                state->values[lookup.vertex_index] = entry_step.entry.value;
            }
        }
    }

    if (status == SXML_STATUS_OK && state->vertex_count > 0) {
        if (options_parsed.has_seeds) {
            for (size_t seed_index = 0; seed_index < seed_list.vertex_count;
                 seed_index += 1) {
                fixpoint_worklist_push(state, seed_list.vertices[seed_index]);
            }
        } else {
            for (size_t vertex_index = 0; vertex_index < state->vertex_count;
                 vertex_index += 1) {
                fixpoint_worklist_push(state, (uint32_t)vertex_index);
            }
        }
    }
    sxml_graph_vertex_list_release(state->allocator, &seed_list);
    return status;
}

static sxml_status fixpoint_build_inputs_map(const sxml_function_call *call,
                                             const fixpoint_state *state,
                                             sxml_item *map_out) {
    const uint32_t vertex_index = state->current_vertex;
    const uint32_t begin_pred = state->predecessors.offsets[vertex_index];
    const uint32_t end_pred = state->predecessors.offsets[vertex_index + 1U];
    const size_t pred_count = (size_t)(end_pred - begin_pred);
    if (pred_count == 0) {
        return sxml_map_make(
            call->item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = NULL, .map_entry_count = 0},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
            map_out);
    }
    void *entries_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        state->allocator,
        (sxml_allocation_request){
            .byte_count = pred_count * sizeof(sxml_map_entry),
            .alignment = alignof(sxml_map_entry)},
        &entries_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_entry *entries = entries_memory;
    for (size_t pred_offset = 0; pred_offset < pred_count; pred_offset += 1) {
        const uint32_t pred_vertex =
            state->predecessors.targets[begin_pred + pred_offset];
        entries[pred_offset] = (sxml_map_entry){
            .key = state->graph.vertices[pred_vertex],
            .value = state->values[pred_vertex],
        };
    }
    status = sxml_map_make(
        call->item_heap,
        &(sxml_map_request){
            .map_entries = {.map_entries = entries,
                            .map_entry_count = pred_count},
            .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
        map_out);
    sxml_allocator_release(state->allocator, entries);
    return status;
}

static sxml_status fixpoint_build_result_map(const sxml_function_call *call,
                                             const fixpoint_state *state,
                                             sxml_sequence *result) {
    if (state->vertex_count == 0) {
        sxml_item empty_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
        const sxml_status status = sxml_map_make(
            call->item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = NULL, .map_entry_count = 0},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
            &empty_map);
        if (status == SXML_STATUS_OK) {
            *result = sxml_sequence_from_item(empty_map);
        }
        return status;
    }
    void *entries_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        state->allocator,
        (sxml_allocation_request){
            .byte_count = state->vertex_count * sizeof(sxml_map_entry),
            .alignment = alignof(sxml_map_entry)},
        &entries_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_entry *entries = entries_memory;
    for (size_t vertex_index = 0; vertex_index < state->vertex_count;
         vertex_index += 1) {
        entries[vertex_index] = (sxml_map_entry){
            .key = state->graph.vertices[vertex_index],
            .value = state->values[vertex_index],
        };
    }
    sxml_item result_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    status = sxml_map_make(
        call->item_heap,
        &(sxml_map_request){
            .map_entries = {.map_entries = entries,
                            .map_entry_count = state->vertex_count},
            .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST},
        &result_map);
    sxml_allocator_release(state->allocator, entries);
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(result_map);
    }
    return status;
}

static void fixpoint_commit_change(fixpoint_state *state) {
    const uint32_t vertex_index = state->current_vertex;
    sxml_sequence_release(state->values[vertex_index]);
    state->values[vertex_index] = state->candidate_value;
    state->candidate_value = sxml_sequence_empty();
    const uint32_t begin_edge = state->graph.offsets[vertex_index];
    const uint32_t end_edge = state->graph.offsets[vertex_index + 1U];
    for (uint32_t edge_index = begin_edge; edge_index < end_edge;
         edge_index += 1U) {
        fixpoint_worklist_push(state, state->graph.targets[edge_index]);
    }
}

static sxml_status step_fixpoint(const sxml_native_step_request *request,
                                 sxml_native_step *step) {
    fixpoint_state *state = request->state;
    const sxml_function_call *call = request->call;
    sxml_status status = SXML_STATUS_OK;

    if (request->step_number == 0) {
        status = fixpoint_initialize(call, state);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    } else if (state->phase == SXML_FIXPOINT_PHASE_AFTER_STEP) {
        fixpoint_release_call_arguments(state);
        state->candidate_value = request->call_result;
        if (state->has_custom_equal) {
            state->call_arguments[0] = state->values[state->current_vertex];
            sxml_sequence_retain(state->call_arguments[0]);
            state->call_arguments[1] = state->candidate_value;
            sxml_sequence_retain(state->call_arguments[1]);
            state->phase = SXML_FIXPOINT_PHASE_AFTER_EQUAL;
            *step = (sxml_native_step){
                .step_kind = SXML_NATIVE_STEP_KIND_CALL,
                .function_item = state->equal_function,
                .arguments = {.sequences = state->call_arguments,
                              .sequence_count = 2U},
            };
            return SXML_STATUS_OK;
        }
        const sxml_sequence pair[2] = {
            state->values[state->current_vertex],
            state->candidate_value,
        };
        const sxml_function_call deep_equal_call = {
            .arguments = {.sequences = pair, .sequence_count = 2U},
            .dynamic_context = call->dynamic_context,
            .item_heap = call->item_heap,
            .error_record = call->error_record,
        };
        sxml_sequence equal_result = sxml_sequence_empty();
        status =
            sxml_function_library_call_deep_equal(&deep_equal_call, &equal_result);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_atomic_datum equal_datum = {.datum_kind = SXML_DATUM_KIND_BOOLEAN};
        status = sxml_atomic_item_get_datum(equal_result.content, &equal_datum);
        sxml_sequence_release(equal_result);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!equal_datum.datum_details.boolean) {
            fixpoint_commit_change(state);
        } else {
            sxml_sequence_release(state->candidate_value);
            state->candidate_value = sxml_sequence_empty();
        }
    } else if (state->phase == SXML_FIXPOINT_PHASE_AFTER_EQUAL) {
        fixpoint_release_call_arguments(state);
        const sxml_sequence equal_result = request->call_result;
        bool is_equal = false;
        if (sxml_sequence_get_representation(equal_result) !=
                SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
            sxml_item_get_kind(equal_result.content) != SXML_ITEM_KIND_ATOMIC) {
            sxml_sequence_release(equal_result);
            return graph_report_invalid_option(
                call,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "graph:fixpoint 'equal' function must return xs:boolean"));
        }
        sxml_atomic_datum equal_datum = {.datum_kind = SXML_DATUM_KIND_BOOLEAN};
        status = sxml_atomic_item_get_datum(equal_result.content, &equal_datum);
        sxml_sequence_release(equal_result);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (equal_datum.datum_kind != SXML_DATUM_KIND_BOOLEAN) {
            return graph_report_invalid_option(
                call,
                SXML_BYTE_VIEW_FROM_LITERAL(
                    "graph:fixpoint 'equal' function must return xs:boolean"));
        }
        is_equal = equal_datum.datum_details.boolean;
        if (!is_equal) {
            fixpoint_commit_change(state);
        } else {
            sxml_sequence_release(state->candidate_value);
            state->candidate_value = sxml_sequence_empty();
        }
    }

    /* Dispatch the next dirty vertex, or finish when worklist is empty. */
    if (state->worklist_count == 0) {
        sxml_sequence result_sequence = sxml_sequence_empty();
        status = fixpoint_build_result_map(call, state, &result_sequence);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        *step = (sxml_native_step){
            .step_kind = SXML_NATIVE_STEP_KIND_FINISH,
            .result = result_sequence,
        };
        return SXML_STATUS_OK;
    }

    if (state->has_max_iterations &&
        state->iteration_count >= state->max_iterations) {
        return graph_report_limit_exceeded(call);
    }
    status = sxml_function_library_charge_steps(call, 1U);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    const uint32_t next_vertex = fixpoint_worklist_pop(state);
    state->current_vertex = next_vertex;
    state->iteration_count += 1U;

    sxml_item inputs_map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    status = fixpoint_build_inputs_map(call, state, &inputs_map);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_item vertex_item = state->graph.vertices[next_vertex];
    sxml_item_retain(vertex_item);
    state->call_arguments[0] = sxml_sequence_from_item(vertex_item);
    state->call_arguments[1] = state->values[next_vertex];
    sxml_sequence_retain(state->call_arguments[1]);
    state->call_arguments[2] = sxml_sequence_from_item(inputs_map);
    state->phase = SXML_FIXPOINT_PHASE_AFTER_STEP;

    *step = (sxml_native_step){
        .step_kind = SXML_NATIVE_STEP_KIND_CALL,
        .function_item = call->arguments.sequences[2].content,
        .arguments = {.sequences = state->call_arguments, .sequence_count = 3U},
    };
    return SXML_STATUS_OK;
}

static const sxml_resumable_native_body fixpoint_body = {
    .step = step_fixpoint,
    .release_state = fixpoint_release_state,
    .state_byte_count = sizeof(fixpoint_state),
    .state_alignment = alignof(fixpoint_state),
};

/* ------------------------------------------------------------ Feature */

static const sxml_function_parameter transpose_parameters[] = {
    SXML_REQUIRED_PARAMETER("graph", "map(*)"),
};

static const sxml_function_parameter reachable_parameters[] = {
    SXML_REQUIRED_PARAMETER("graph", "map(*)"),
    SXML_REQUIRED_PARAMETER("roots", "xs:anyAtomicType*"),
    SXML_OPTIONAL_PARAMETER("options", "map(*)?"),
};

static const sxml_function_parameter topological_sort_parameters[] = {
    SXML_REQUIRED_PARAMETER("graph", "map(*)"),
};

static const sxml_function_parameter scc_parameters[] = {
    SXML_REQUIRED_PARAMETER("graph", "map(*)"),
};

static const sxml_function_parameter dominators_parameters[] = {
    SXML_REQUIRED_PARAMETER("graph", "map(*)"),
    SXML_REQUIRED_PARAMETER("entry", "xs:anyAtomicType"),
};

static const sxml_function_parameter dominates_parameters[] = {
    SXML_REQUIRED_PARAMETER("idom", "map(*)"),
    SXML_REQUIRED_PARAMETER("a", "xs:anyAtomicType"),
    SXML_REQUIRED_PARAMETER("b", "xs:anyAtomicType"),
};

static const sxml_function_parameter shortest_path_parameters[] = {
    SXML_REQUIRED_PARAMETER("graph", "map(*)"),
    SXML_REQUIRED_PARAMETER("from", "xs:anyAtomicType*"),
    SXML_REQUIRED_PARAMETER("to", "xs:anyAtomicType*"),
};

static const sxml_function_parameter fixpoint_parameters[] = {
    SXML_REQUIRED_PARAMETER("graph", "map(*)"),
    SXML_REQUIRED_PARAMETER("initial", "map(*)"),
    SXML_REQUIRED_PARAMETER("step", "fn(xs:anyAtomicType, item()*, map(*)) as item()*"),
    SXML_OPTIONAL_PARAMETER("options", "map(*)?"),
};

#define SXML_GRAPH_ROW(name_text, parameter_array, result_text, row_properties, body) \
    {                                                                                 \
        .function_namespace = SXML_NAMESPACE_GRAPH,                                   \
        .properties = (row_properties),                                               \
        .local_name = SXML_BYTE_VIEW_INITIALIZER(name_text),                          \
        .parameters = {(parameter_array),                                             \
                       sizeof(parameter_array) / sizeof((parameter_array)[0])},       \
        .result_type = SXML_BYTE_VIEW_INITIALIZER(result_text),                       \
        .call = (body),                                                               \
        .resumable_body = NULL                                                        \
    }

static const sxml_native_function graph_functions[] = {
    SXML_GRAPH_ROW("transpose", transpose_parameters, "map(*)",
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT, call_transpose),
    SXML_GRAPH_ROW("reachable", reachable_parameters, "xs:anyAtomicType*",
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT, call_reachable),
    SXML_GRAPH_ROW("topological-sort", topological_sort_parameters,
                   "xs:anyAtomicType*",
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT,
                   call_topological_sort),
    SXML_GRAPH_ROW("scc", scc_parameters, "array(xs:anyAtomicType+)*",
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT, call_scc),
    SXML_GRAPH_ROW("dominators", dominators_parameters,
                   "map(xs:string, item()*)",
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT, call_dominators),
    SXML_GRAPH_ROW("dominates", dominates_parameters, "xs:boolean",
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT, call_dominates),
    SXML_GRAPH_ROW("shortest-path", shortest_path_parameters,
                   "xs:anyAtomicType*",
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT,
                   call_shortest_path),
    {
        .function_namespace = SXML_NAMESPACE_GRAPH,
        .properties = SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT |
                      SXML_NATIVE_FUNCTION_CALLS_FUNCTION_ITEMS,
        .local_name = SXML_BYTE_VIEW_INITIALIZER("fixpoint"),
        .parameters = {fixpoint_parameters,
                       sizeof(fixpoint_parameters) /
                           sizeof(fixpoint_parameters[0])},
        .result_type = SXML_BYTE_VIEW_INITIALIZER("map(*)"),
        .call = NULL,
        .resumable_body = &fixpoint_body,
    },
};

/* Not named sxml_function_library_<part>: not a registered part (D191). */
static const sxml_native_function_view graph_library_functions =
    SXML_LIBRARY_PART(graph_functions);

static const sxml_optional_feature_namespace_binding graph_namespace_bindings[] = {
    {.namespace_prefix = SXML_BYTE_VIEW_INITIALIZER("graph"),
     .namespace_uri = SXML_BYTE_VIEW_INITIALIZER("urn:sxml:graph")},
};

const sxml_optional_feature_definition sxml_graph_feature_definition = {
    .feature_kind = SXML_OPTIONAL_FEATURE_KIND_GRAPH,
    .feature_name = SXML_BYTE_VIEW_INITIALIZER("graph"),
    .operations = &graph_library_functions,
    .finalize_state = NULL,
    .library_functions = &graph_library_functions,
    .namespace_bindings = {.bindings = graph_namespace_bindings,
                           .binding_count = sizeof(graph_namespace_bindings) /
                                            sizeof(graph_namespace_bindings[0])},
};

sxml_optional_feature sxml_graph_feature(void) {
    return (sxml_optional_feature){.definition = &sxml_graph_feature_definition};
}
