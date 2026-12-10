#pragma once

#include "sxml/memory.h"
#include "sxml/status.h"
#include "sxml/xdm.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Dense CSR graph representation and iterative graph algorithms behind the
 * urn:sxml:graph module (D338): transpose/predecessors, reachability
 * traversals, Kahn topological sort, iterative Tarjan SCC, iterative
 * Lengauer-Tarjan dominators with Cytron dominance frontiers, unweighted
 * shortest paths, and RPO priority ranking for fixpoint iteration.
 *
 * Internal to sxml. Zero C recursion (D71): every algorithm uses explicit
 * stacks in the caller's sxml_allocator.
 */

/* Error kinds reported by the graph engine before XDM mapping. */
typedef enum sxml_graph_error {
    SXML_GRAPH_ERROR_NONE = 0,
    SXML_GRAPH_ERROR_INVALID_GRAPH,
    SXML_GRAPH_ERROR_CYCLE,
} sxml_graph_error;

/* Traversal order for sxml_graph_reachable. */
typedef enum sxml_graph_order {
    SXML_GRAPH_ORDER_BFS = 0,
    SXML_GRAPH_ORDER_PREORDER,
    SXML_GRAPH_ORDER_POSTORDER,
    SXML_GRAPH_ORDER_RPO,
} sxml_graph_order;

/* Step meter callback (as sxml_source_code_step_meter). */
typedef struct sxml_graph_meter_operations {
    sxml_status (*charge)(void *state, uint64_t step_count);
} sxml_graph_meter_operations;

typedef struct sxml_graph_meter {
    void *state;
    const sxml_graph_meter_operations *operations;
} sxml_graph_meter;

/* One slot in the vertex open-addressing hash table. */
typedef struct sxml_graph_slot {
    uint64_t key_hash;
    /* 0 = empty; vertex_number - 1 = dense vertex index. */
    uint32_t vertex_number;
} sxml_graph_slot;

/* Dense CSR directed graph with retained atomic vertex keys. */
typedef struct sxml_graph {
    sxml_allocator allocator;
    sxml_graph_meter meter;
    sxml_item *vertices;
    size_t vertex_count;
    size_t vertex_capacity;
    uint32_t *offsets;
    size_t offset_capacity;
    uint32_t *targets;
    size_t edge_count;
    size_t edge_capacity;
    sxml_graph_slot *slots;
    size_t slot_count;
} sxml_graph;

/* CSR edge list without vertex table (predecessors, children, frontiers). */
typedef struct sxml_graph_csr {
    uint32_t *offsets;
    uint32_t *targets;
    size_t vertex_count;
    size_t edge_count;
} sxml_graph_csr;

/* Dense vertex list owned by the caller's allocator. */
typedef struct sxml_graph_vertex_list {
    uint32_t *vertices;
    size_t vertex_count;
    size_t vertex_capacity;
} sxml_graph_vertex_list;

/* Strongly connected components in topological condensation-DAG order. */
typedef struct sxml_graph_components {
    uint32_t *offsets;
    uint32_t *members;
    size_t component_count;
    size_t member_count;
} sxml_graph_components;

/* Dominator tree, frontiers, and RPO over vertices reachable from entry. */
typedef struct sxml_graph_dominator_tree {
    /* Vertices reachable from entry in reverse postorder. */
    uint32_t *rpo_vertices;
    size_t reachable_count;
    /* Indexed by RPO position 0..reachable_count-1: immediate dominator as
       a dense vertex index, or UINT32_MAX for the entry vertex. */
    uint32_t *immediate_dominators;
    /* Indexed by RPO position 0..reachable_count-1: dominator-tree children
       as dense vertex indices, in RPO order. */
    sxml_graph_csr children;
    /* Indexed by RPO position 0..reachable_count-1: dominance frontier
       vertices as dense vertex indices, in RPO order. */
    sxml_graph_csr frontiers;
} sxml_graph_dominator_tree;

typedef struct sxml_graph_build_request {
    sxml_allocator allocator;
    sxml_graph_meter meter;
    sxml_item map_item;
    sxml_error_record *error_record;
    sxml_graph_error *graph_error;
} sxml_graph_build_request;

typedef struct sxml_graph_vertex_lookup {
    bool is_found;
    uint32_t vertex_index;
} sxml_graph_vertex_lookup;

typedef struct sxml_graph_reachable_request {
    const uint32_t *roots;
    size_t root_count;
    sxml_graph_order order;
    bool include_roots;
} sxml_graph_reachable_request;

typedef struct sxml_graph_path_request {
    const uint32_t *from_vertices;
    size_t from_count;
    const uint32_t *to_vertices;
    size_t to_count;
} sxml_graph_path_request;

SXML_NODISCARD sxml_status sxml_graph_build(
    const sxml_graph_build_request *request, sxml_graph *graph);

void sxml_graph_release(sxml_graph *graph);

void sxml_graph_find_vertex(const sxml_graph *graph, sxml_item vertex_key,
                            sxml_graph_vertex_lookup *lookup);

SXML_NODISCARD sxml_status sxml_graph_intern_isolated_vertex(
    sxml_graph *graph, sxml_item vertex_key, uint32_t *vertex_index);

SXML_NODISCARD sxml_status sxml_graph_build_predecessors(
    const sxml_graph *graph, sxml_graph_csr *predecessors);

void sxml_graph_csr_release(sxml_allocator allocator, sxml_graph_csr *csr);

void sxml_graph_vertex_list_release(sxml_allocator allocator,
                                    sxml_graph_vertex_list *list);

SXML_NODISCARD sxml_status sxml_graph_reachable(
    const sxml_graph *graph, const sxml_graph_reachable_request *request,
    sxml_graph_vertex_list *output);

SXML_NODISCARD sxml_status sxml_graph_topological_sort(
    const sxml_graph *graph, sxml_graph_vertex_list *output,
    sxml_graph_error *graph_error);

SXML_NODISCARD sxml_status sxml_graph_scc(const sxml_graph *graph,
                                          sxml_graph_components *output);

void sxml_graph_components_release(sxml_allocator allocator,
                                   sxml_graph_components *components);

SXML_NODISCARD sxml_status sxml_graph_dominators(
    const sxml_graph *graph, uint32_t entry_vertex,
    sxml_graph_dominator_tree *output);

void sxml_graph_dominator_tree_release(sxml_allocator allocator,
                                       sxml_graph_dominator_tree *tree);

SXML_NODISCARD sxml_status sxml_graph_shortest_path(
    const sxml_graph *graph, const sxml_graph_path_request *request,
    sxml_graph_vertex_list *output);

/* Fills ranks[0..graph->vertex_count-1] with deterministic RPO/topological
   priority ranks 0..vertex_count-1 (lower rank runs earlier in fixpoint). */
SXML_NODISCARD sxml_status sxml_graph_compute_priority_ranks(
    const sxml_graph *graph, const sxml_graph_csr *predecessors,
    uint32_t *ranks);
