#include "bench.h"
#include "sxml/xquery.h"
#include "xdm_internal.h"
#include "xdm_map_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <valgrind/callgrind.h>

enum { SXML_GRAPH_ROOT_ID = 1, SXML_GRAPH_ID_LIMIT = 4095, SXML_GRAPH_EDGE_LIMIT = 6 };

static const char layer_query[] =
    "declare variable $candidates external; declare variable $seen external;"
    "declare variable $weight external;"
    "let $next := distinct-values($candidates)"
    "let $entries := for $id in $next return map:entry($id, true())"
    "return [$next, map:merge(($seen, $entries)),"
    "        sum(for $id in $next return $id * $weight)]";

typedef struct graph_row {
    sxml_item array;
    size_t count;
} graph_row;

typedef struct packed_row {
    uint16_t neighbors[SXML_GRAPH_EDGE_LIMIT];
    uint16_t count;
} packed_row;

typedef struct control {
    bench *host;
    sxml_item_heap *heap;
    sxml_item adjacency;
    sxml_xquery_query *layer;
    packed_row *packed;
    sxml_map_entry *snapshot_entries;
    bool keep_xdm_snapshots;
    bool lookup_xdm_seen;
} control;

_Noreturn static void fail(const char *description) {
    (void)fprintf(stderr, "Graph control failed to %s\n", description);
    exit(EXIT_FAILURE);
}

static void check(sxml_status status, const char *description) {
    if (status != SXML_STATUS_OK) {
        fail(description);
    }
}

static graph_row get_row(sxml_item adjacency, size_t vertex) {
    sxml_sequence neighbors;
    check(sxml_array_get_member(adjacency, vertex - 1, &neighbors), "find a vertex");
    graph_row row = {.array = neighbors.content};
    check(sxml_array_get_size(row.array, &row.count), "read the adjacency row");
    return row;
}

static sxml_item get_neighbor(graph_row row, size_t index) {
    sxml_sequence neighbor;
    check(sxml_array_get_member(row.array, index, &neighbor), "read a neighbor");
    return neighbor.content;
}

static size_t vertex_id(sxml_item item) {
    if (item.representation != SXML_ITEM_REPRESENTATION_INTEGER || item.payload.integer <= 0 ||
        item.payload.integer > SXML_GRAPH_ID_LIMIT) {
        fail("read an inline integer vertex ID");
    }
    return (size_t)item.payload.integer;
}

static sxml_map_entry visited_entry(size_t vertex) {
    return (sxml_map_entry){
        .key = sxml_atomic_item_from_integer((int64_t)vertex),
        .value = sxml_sequence_from_item(sxml_atomic_item_true()),
    };
}

static sxml_item make_seen(sxml_item_heap *heap, const sxml_map_entry *entries, size_t count) {
    sxml_item seen;
    check(sxml_map_make(heap, &(sxml_map_request){
        .map_entries = {.map_entries = entries, .map_entry_count = count}}, &seen),
        "create a visited map");
    return seen;
}

static sxml_item initial_seen(sxml_item_heap *heap) {
    const sxml_map_entry root = visited_entry(SXML_GRAPH_ROOT_ID);
    return make_seen(heap, &root, 1);
}

static bool has_key(sxml_item seen, sxml_item key) {
    sxml_map_key_presence presence;
    check(sxml_map_has_key(seen, key, &presence), "look up a visited vertex");
    return presence == SXML_MAP_KEY_PRESENT;
}

static sxml_sequence scan_candidates(const control *run, sxml_sequence frontier, sxml_item seen) {
    sxml_sequence_builder *builder;
    check(sxml_sequence_builder_create(
        run->host->allocator, &(sxml_sequence_builder_configuration){.item_heap = run->heap},
        &builder), "create the candidate builder");
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(frontier);
    for (;;) {
        sxml_iteration_step vertex;
        check(sxml_sequence_iterator_next(&iterator, NULL, &vertex), "advance the frontier");
        if (!vertex.has_item) {
            break;
        }
        const graph_row row = get_row(run->adjacency, vertex_id(vertex.item));
        for (size_t neighbor_index = 0; neighbor_index < row.count; ++neighbor_index) {
            const sxml_item neighbor = get_neighbor(row, neighbor_index);
            if (!has_key(seen, neighbor)) {
                check(sxml_sequence_builder_append_item(builder, neighbor), "append a candidate");
            }
        }
    }
    sxml_sequence candidates;
    check(sxml_sequence_builder_finish(builder, &candidates), "finish the candidate sequence");
    sxml_sequence_builder_destroy(builder);
    return candidates;
}

static sxml_sequence layer_member(sxml_item array, size_t index) {
    sxml_sequence value;
    check(sxml_array_get_member(array, index, &value), "read a layer result");
    sxml_sequence_retain(value);
    return value;
}

static uint64_t scan_only(const control *run) {
    sxml_variable_binding variables[] = {
        {.variable_name = sxml_bench_name(run->host, TEXT("candidates"))},
        {.variable_name = sxml_bench_name(run->host, TEXT("seen")),
         .value = {.content = initial_seen(run->heap)}},
        {.variable_name = sxml_bench_name(run->host, TEXT("weight"))},
    };
    sxml_sequence *const candidates = &variables[0].value;
    sxml_sequence *const seen = &variables[1].value;
    sxml_sequence *const weight = &variables[2].value;
    const sxml_xquery_evaluation_request request = {
        .dynamic_context = {.variable_bindings = {.variable_bindings = variables,
                                                  .variable_binding_count = 3}},
        .error_record = &run->host->error,
    };
    sxml_sequence frontier =
        sxml_sequence_from_item(sxml_atomic_item_from_integer(SXML_GRAPH_ROOT_ID));
    uint64_t score = SXML_GRAPH_ROOT_ID;
    for (int64_t depth = 2; frontier.content.representation != SXML_ITEM_REPRESENTATION_NONE; ++depth) {
        *candidates = scan_candidates(run, frontier, seen->content);
        *weight = sxml_sequence_from_item(sxml_atomic_item_from_integer(depth));
        sxml_sequence result;
        check(sxml_xquery_query_evaluate(run->layer, &request, &result), "evaluate a layer");
        sxml_sequence_release(*candidates);
        sxml_sequence_release(frontier);
        sxml_sequence_release(*seen);
        frontier = layer_member(result.content, 0);
        *seen = layer_member(result.content, 1);
        const sxml_sequence cost = layer_member(result.content, 2);
        if (cost.content.representation != SXML_ITEM_REPRESENTATION_INTEGER ||
            cost.content.payload.integer < 0) {
            fail("read the layer cost");
        }
        score += (uint64_t)cost.content.payload.integer;
        sxml_sequence_release(cost);
        sxml_sequence_release(result);
    }
    sxml_sequence_release(*seen);
    return score;
}

static void mark_seen(sxml_item_heap *heap, sxml_item *seen, size_t vertex) {
    const sxml_map_entry entry = visited_entry(vertex);
    const sxml_map_update update = {
        .map = *seen, .key = entry.key, .value = entry.value,
    };
    sxml_item next;
    check(sxml_map_put_if_absent(heap, &update, &next), "extend the visited map");
    sxml_item_release(*seen);
    *seen = next;
}

static uint64_t fused_layers(const control *run) {
    uint8_t marks[SXML_GRAPH_ID_LIMIT + 1] = {0};
    uint16_t queue[SXML_GRAPH_ID_LIMIT];
    queue[0] = SXML_GRAPH_ROOT_ID;
    sxml_item seen = {0};
    if (run->keep_xdm_snapshots) {
        seen = initial_seen(run->heap);
    }
    if (run->snapshot_entries != NULL) {
        run->snapshot_entries[0] = visited_entry(SXML_GRAPH_ROOT_ID);
    }
    marks[SXML_GRAPH_ROOT_ID] = 1;
    size_t head = 0;
    size_t tail = 1;
    uint64_t score = SXML_GRAPH_ROOT_ID;
    for (uint64_t weight = 2; head < tail; ++weight) {
        const size_t end = tail;
        while (head < end) {
            const size_t vertex = queue[head++];
            const packed_row *packed = run->packed == NULL ? NULL : &run->packed[vertex];
            const graph_row row = packed == NULL ? get_row(run->adjacency, vertex) : (graph_row){0};
            const size_t count = packed == NULL ? row.count : packed->count;
            for (size_t edge_index = 0; edge_index < count; ++edge_index) {
                size_t neighbor;
                if (packed != NULL) {
                    neighbor = packed->neighbors[edge_index];
                } else {
                    const sxml_item key = get_neighbor(row, edge_index);
                    neighbor = vertex_id(key);
                    if (run->lookup_xdm_seen && has_key(seen, key)) {
                        continue;
                    }
                }
                /* The pending IDs deduplicate this layer in first-seen order.
                   With a dense visited set the same marks also cover earlier layers. */
                if (marks[neighbor] == 0) {
                    marks[neighbor] = 1;
                    queue[tail++] = (uint16_t)neighbor;
                }
            }
        }
        for (size_t queue_index = end; queue_index < tail; ++queue_index) {
            score += queue[queue_index] * weight;
            if (run->snapshot_entries != NULL) {
                run->snapshot_entries[queue_index] = visited_entry(queue[queue_index]);
            } else if (run->keep_xdm_snapshots) {
                mark_seen(run->heap, &seen, queue[queue_index]);
            }
        }
        if (run->snapshot_entries != NULL && end < tail) {
            const sxml_item next = make_seen(run->heap, run->snapshot_entries, tail);
            sxml_item_release(seen);
            seen = next;
        }
    }
    sxml_item_release(seen);
    return score;
}

static void pack(const control *run, packed_row *packed) {
    size_t count = 0;
    check(sxml_array_get_size(run->adjacency, &count), "read the graph size");
    if (count > SXML_GRAPH_ID_LIMIT) {
        fail("fit the graph in packed storage");
    }
    for (size_t vertex = 1; vertex <= count; ++vertex) {
        const graph_row row = get_row(run->adjacency, vertex);
        if (row.count > SXML_GRAPH_EDGE_LIMIT) {
            fail("fit the adjacency row in packed storage");
        }
        packed[vertex].count = (uint16_t)row.count;
        for (size_t edge_index = 0; edge_index < row.count; ++edge_index) {
            packed[vertex].neighbors[edge_index] =
                (uint16_t)vertex_id(get_neighbor(row, edge_index));
        }
    }
}

void sxml_bench_measure_graph_control(bench *host, const bench_graph_workload *workload) {
    const char *mode = workload->mode;
    const unsigned repeats = workload->repeats;
    const uint64_t expected = workload->expected_checksum;
    control run = {.host = host, .heap = host->heap, .adjacency = workload->edges.content};
    uint64_t (*evaluate)(const control *) = fused_layers;
    const bool pack_on_entry = strcmp(mode, "graph-pack-on-entry") == 0;
    if (strcmp(mode, "graph-fused-scan") == 0) {
        check(sxml_xquery_query_create(
                  host->allocator,
                  &(sxml_xquery_query_configuration){.processor = host->processor,
                                                     .expression_text = TEXT(layer_query),
                                                     .error_record = &host->error},
                  &run.layer),
              "compile the layer query");
        evaluate = scan_only;
    } else if (strcmp(mode, "graph-fused-xdm") == 0) {
        run.keep_xdm_snapshots = true;
        run.lookup_xdm_seen = true;
    } else if (strcmp(mode, "graph-dense-lookup") == 0) {
        run.keep_xdm_snapshots = true;
    } else if (strcmp(mode, "graph-bulk-snapshots") == 0) {
        run.keep_xdm_snapshots = true;
        run.lookup_xdm_seen = true;
        run.snapshot_entries = sxml_bench_allocate(sxml_default_allocator(),
                                                   SXML_GRAPH_ID_LIMIT * sizeof(sxml_map_entry));
    } else if (strcmp(mode, "graph-packed") == 0 || pack_on_entry) {
        run.packed = sxml_bench_allocate(sxml_default_allocator(),
                                         (SXML_GRAPH_ID_LIMIT + 1) * sizeof(packed_row));
        if (!pack_on_entry) {
            pack(&run, run.packed);
        }
    }
    if (pack_on_entry) {
        pack(&run, run.packed);
    }
    if (evaluate(&run) != expected) {
        fail("match the graph checksum");
    }
    uint64_t results[3];
    if (repeats != sizeof results / sizeof results[0]) {
        fail("fit the results buffer");
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned repeat = 0; repeat < repeats; ++repeat) {
        if (pack_on_entry) {
            pack(&run, run.packed);
        }
        results[repeat] = evaluate(&run);
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned repeat = 0; repeat < repeats; ++repeat) {
        if (results[repeat] != expected) {
            fail("match the graph checksum");
        }
    }
    sxml_xquery_query_destroy(run.layer);
    sxml_allocator_release(sxml_default_allocator(), run.snapshot_entries);
    sxml_allocator_release(sxml_default_allocator(), run.packed);
    (void)printf("checksum %" PRIu64 "\n", expected);
}
