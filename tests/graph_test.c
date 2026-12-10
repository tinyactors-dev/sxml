/*
 * Tests for the graph:* extension module in urn:sxml:graph (src/graph.c,
 * src/function_library_graph.c; D338): feature registration, transpose,
 * reachable, topological-sort, scc, dominators (including irreducible CFGs
 * and self-loops), dominates, shortest-path, and fixpoint (forward/backward
 * dataflow, custom equal, seeds, max-iterations, RPO single-pass DAG, error
 * cleanup), plus deep-chain non-recursion and leak checks.
 */
#include "graph_internal.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/xdm.h"
#include "sxml/xquery.h"
#include "test_runner.h"

#include <string.h>

#define TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)
#define PROLOG "declare namespace graph = 'urn:sxml:graph'; "

typedef struct graph_fixture {
    sxml_counting_allocator *counting_allocator;
    sxml_processor *processor;
    sxml_output_buffer *output_buffer;
} graph_fixture;

typedef struct fixture_options {
    bool enables_feature;
} fixture_options;

static sxml_allocator fixture_allocator(const graph_fixture *fixture) {
    return sxml_counting_allocator_as_allocator(fixture->counting_allocator);
}

static sxml_status fixture_create(const fixture_options *options,
                                  graph_fixture *fixture) {
    *fixture = (graph_fixture){0};
    sxml_status status = sxml_counting_allocator_create(
        sxml_default_allocator(),
        &(sxml_counting_allocator_configuration){
            .backing_allocator = sxml_default_allocator(),
            .failing_allocation_number = 0},
        &fixture->counting_allocator);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_allocator allocator = fixture_allocator(fixture);
    const sxml_optional_feature feature = sxml_graph_feature();
    status = sxml_processor_create(
        allocator,
        &(sxml_processor_configuration){
            .allocator = allocator,
            .optional_features =
                {.optional_features = &feature,
                 .optional_feature_count = options->enables_feature ? 1U : 0U}},
        &fixture->processor);
    if (status == SXML_STATUS_OK) {
        status = sxml_output_buffer_create(
            sxml_default_allocator(),
            &(sxml_output_buffer_configuration){
                .allocator = sxml_default_allocator(), .maximum_byte_count = 0},
            &fixture->output_buffer);
    }
    return status;
}

static bool fixture_destroy(graph_fixture *fixture) {
    bool has_no_leak = true;
    if (fixture->processor != NULL) {
        sxml_item_heap *item_heap =
            sxml_processor_get_item_heap(fixture->processor);
        sxml_item_heap_clear_raised_error(item_heap);
        has_no_leak =
            sxml_item_heap_read_counts(item_heap).live_cell_count == 0;
    }
    sxml_processor_destroy(fixture->processor);
    sxml_output_buffer_destroy(fixture->output_buffer);
    if (fixture->counting_allocator != NULL) {
        has_no_leak =
            has_no_leak &&
            sxml_counting_allocator_read_counts(fixture->counting_allocator)
                    .live_allocation_count == 0;
        sxml_counting_allocator_destroy(fixture->counting_allocator);
    }
    return has_no_leak;
}

static sxml_byte_view text_of(const char *text) {
    return (sxml_byte_view){.bytes = (const uint8_t *)text,
                            .byte_count = strlen(text)};
}

static sxml_status run_query(const graph_fixture *fixture,
                             const char *query_text,
                             sxml_error_record *error_record) {
    memset(error_record, 0, sizeof(*error_record));
    sxml_output_buffer_clear(fixture->output_buffer);
    sxml_xquery_query *query = NULL;
    sxml_status status = sxml_xquery_query_create(
        fixture_allocator(fixture),
        &(sxml_xquery_query_configuration){
            .processor = fixture->processor,
            .expression_text = text_of(query_text),
            .source_name = TEXT("graph_test.xq"),
            .error_record = error_record},
        &query);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_sequence result = sxml_sequence_empty();
    status = sxml_xquery_query_evaluate(
        query, &(sxml_xquery_evaluation_request){.error_record = error_record},
        &result);
    if (status == SXML_STATUS_OK) {
        const sxml_serialization_parameters parameters = {
            .serialization_method = SXML_SERIALIZATION_METHOD_ADAPTIVE,
            .has_item_separator = true,
            .item_separator = TEXT("\n")};
        status = sxml_serialize_sequence(
            sxml_processor_get_item_heap(fixture->processor),
            &(sxml_serialization_request){.value = result,
                                          .serialization_parameters = parameters,
                                          .error_record = error_record},
            sxml_output_buffer_as_output_stream(fixture->output_buffer));
    }
    sxml_sequence_release(result);
    sxml_xquery_query_destroy(query);
    return status;
}

typedef struct query_expectation {
    const char *query_text;
    const char *expected_output;
} query_expectation;

static bool expect_output(const graph_fixture *fixture,
                          query_expectation expectation) {
    sxml_error_record error_record;
    const sxml_status status =
        run_query(fixture, expectation.query_text, &error_record);
    if (status != SXML_STATUS_OK) {
        return false;
    }
    const sxml_byte_view actual =
        sxml_output_buffer_get_bytes(fixture->output_buffer);
    return sxml_byte_view_equals(actual, text_of(expectation.expected_output));
}

typedef struct error_expectation {
    const char *query_text;
    const char *expected_local_name;
} error_expectation;

static bool expect_error(const graph_fixture *fixture,
                         error_expectation expectation) {
    sxml_error_record error_record;
    const sxml_status status =
        run_query(fixture, expectation.query_text, &error_record);
    return status != SXML_STATUS_OK &&
           sxml_byte_view_equals(error_record.code.local_name,
                                 text_of(expectation.expected_local_name));
}

/* --------------------------------------------------------------- Cases */

static void test_feature_registration_and_absence(sxml_test_state *state) {
    SXML_TEST_EXPECT(
        state, sxml_byte_view_equals(
                   sxml_optional_feature_get_name(sxml_graph_feature()),
                   TEXT("graph")));
    const sxml_optional_feature_view all_features =
        sxml_all_optional_features();
    bool is_listed = false;
    for (size_t feature_index = 0;
         feature_index < all_features.optional_feature_count;
         feature_index += 1) {
        if (all_features.optional_features[feature_index].definition ==
            sxml_graph_feature().definition) {
            is_listed = true;
        }
    }
    SXML_TEST_EXPECT(state, is_listed);

    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = false}, &fixture) ==
            SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_error(&fixture,
                     (error_expectation){
                         .query_text = PROLOG "graph:transpose({})",
                         .expected_local_name = "XPST0017"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_transpose_and_validation(sxml_test_state *state) {
    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = true}, &fixture) ==
            SXML_STATUS_OK);
    static const query_expectation cases[] = {
        {PROLOG "graph:transpose({})", "{}"},
        {PROLOG "graph:transpose({ 'main': ('parse', 'emit'), 'parse': 'lex' })",
         "{\"main\":(),\"parse\":\"main\",\"emit\":\"main\",\"lex\":\"parse\"}"},
        /* Array-valued adjacency, deduplication of parallel edges, self-loops,
           and integer vertex keys. */
        {PROLOG "graph:transpose({ 1: [2, 2, 1], 2: [3] })",
         "{1:1,2:1,3:2}"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state, expect_output(&fixture, cases[case_index]));
    }
    static const error_expectation error_cases[] = {
        {PROLOG "graph:transpose({ 'a': {} })", "invalid-graph"},
        {PROLOG "graph:transpose({ 'a': (['b'], ['c']) })", "invalid-graph"},
        {PROLOG "graph:transpose({ 'a': [()] })", "invalid-graph"},
        {PROLOG "graph:transpose({ 'a': [('b', 'c')] })", "invalid-graph"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(error_cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state,
                         expect_error(&fixture, error_cases[case_index]));
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_reachable(sxml_test_state *state) {
    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = true}, &fixture) ==
            SXML_STATUS_OK);
    static const query_expectation cases[] = {
        {PROLOG
         "let $g := { 'entry': ('then', 'else'), 'then': 'merge', 'else': "
         "'merge', 'dead': 'merge' } "
         "return graph:reachable($g, 'entry')",
         "\"entry\"\n\"then\"\n\"else\"\n\"merge\""},
        {PROLOG
         "let $g := { 'entry': ('then', 'else'), 'then': 'merge', 'else': "
         "'merge', 'dead': 'merge' } "
         "return graph:reachable($g, 'entry', { 'order': 'preorder' })",
         "\"entry\"\n\"then\"\n\"merge\"\n\"else\""},
        {PROLOG
         "let $g := { 'entry': ('then', 'else'), 'then': 'merge', 'else': "
         "'merge', 'dead': 'merge' } "
         "return graph:reachable($g, 'entry', { 'order': 'postorder' })",
         "\"merge\"\n\"then\"\n\"else\"\n\"entry\""},
        {PROLOG
         "let $g := { 'entry': ('then', 'else'), 'then': 'merge', 'else': "
         "'merge', 'dead': 'merge' } "
         "return graph:reachable($g, 'entry', { 'order': 'rpo' })",
         "\"entry\"\n\"else\"\n\"then\"\n\"merge\""},
        /* Strict transitive closure: acyclic omits root, cyclic includes it. */
        {PROLOG
         "graph:reachable({ 'a': 'b', 'b': 'c' }, 'a', { 'include-roots': "
         "false() })",
         "\"b\"\n\"c\""},
        {PROLOG
         "graph:reachable({ 'a': 'b', 'b': 'a' }, 'a', { 'include-roots': "
         "false() })",
         "\"b\"\n\"a\""},
        /* Absent root is treated as an isolated vertex. */
        {PROLOG "graph:reachable({ 'a': 'b' }, ('ghost', 'ghost'))",
         "\"ghost\""},
        {PROLOG
         "graph:reachable({ 'a': 'b' }, 'ghost', { 'include-roots': false() })",
         ""},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state, expect_output(&fixture, cases[case_index]));
    }
    SXML_TEST_EXPECT(
        state,
        expect_error(
            &fixture,
            (error_expectation){
                .query_text =
                    PROLOG "graph:reachable({ 'a': 'b' }, 'a', { 'order': 'bogus' })",
                .expected_local_name = "invalid-option"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_topological_sort_and_scc(sxml_test_state *state) {
    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = true}, &fixture) ==
            SXML_STATUS_OK);
    static const query_expectation cases[] = {
        {PROLOG "graph:topological-sort({})", ""},
        {PROLOG
         "graph:topological-sort({ 'lex': 'parse', 'parse': ('check', "
         "'lower'), 'check': 'emit', 'lower': 'emit' })",
         "\"lex\"\n\"parse\"\n\"check\"\n\"lower\"\n\"emit\""},
        {PROLOG
         "graph:scc({ 'main': 'even', 'even': 'odd', 'odd': ('even', 'print') })",
         "[\"main\"]\n[\"even\",\"odd\"]\n[\"print\"]"},
        {PROLOG "graph:scc({})", ""},
        /* Self-loop stays a size-1 component in topological order. */
        {PROLOG "graph:scc({ 'a': ('a', 'b'), 'b': () })", "[\"a\"]\n[\"b\"]"},
        /* 2000-vertex deep chain proves iterative Tarjan and Kahn avoid C
           stack overflow (D71). */
        {PROLOG
         "let $g := map:merge((1 to 2000) ! map:entry(., if (. < 2000) then . + 1 else ())) "
         "return count(graph:topological-sort($g)) || ':' || count(graph:scc($g))",
         "\"2000:2000\""},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state, expect_output(&fixture, cases[case_index]));
    }
    static const error_expectation error_cases[] = {
        {PROLOG "graph:topological-sort({ 'a': 'b', 'b': 'a' })", "cycle"},
        {PROLOG "graph:topological-sort({ 'a': 'a' })", "cycle"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(error_cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state,
                         expect_error(&fixture, error_cases[case_index]));
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_dominators_and_dominates(sxml_test_state *state) {
    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = true}, &fixture) ==
            SXML_STATUS_OK);
    static const query_expectation cases[] = {
        /* Diamond CFG with dead block omitted. */
        {PROLOG
         "let $dom := graph:dominators({ 'entry': ('then', 'else'), 'then': "
         "'merge', 'else': 'merge', 'merge': (), 'dead': 'merge' }, 'entry') "
         "return deep-equal($dom?idom, { 'entry': (), 'then': 'entry', 'else': "
         "'entry', 'merge': 'entry' }) and "
         "deep-equal($dom?frontiers, { 'entry': (), 'then': 'merge', 'else': "
         "'merge', 'merge': () })",
         "true()"},
        /* Loop CFG: head dominates body, body has frontier {head}. */
        {PROLOG
         "let $dom := graph:dominators({ 'entry': 'head', 'head': ('body', "
         "'exit'), 'body': 'head' }, 'entry') "
         "return (graph:dominates($dom, 'head', 'body'), "
         "graph:dominates($dom?idom, 'head', 'head'), "
         "graph:dominates($dom, 'body', 'exit'), "
         "graph:dominates($dom, 'dead', 'dead'), "
         "$dom?frontiers('body'))",
         "true()\ntrue()\nfalse()\nfalse()\n\"head\""},
        /* Irreducible two-entry loop CFG: entry -> (a, b), a -> (b, c),
           b -> (a, c). Both a and b are immediately dominated by entry, and
           DF(a) = {b, c}, DF(b) = {a, c}. */
        {PROLOG
         "let $dom := graph:dominators({ 'entry': ('a', 'b'), 'a': ('b', 'c'), "
         "'b': ('a', 'c'), 'c': () }, 'entry') "
         "return deep-equal($dom?idom, { 'entry': (), 'a': 'entry', 'b': "
         "'entry', 'c': 'entry' }) and "
         "deep-equal(sort($dom?frontiers('a')), ('b', 'c')) and "
         "deep-equal(sort($dom?frontiers('b')), ('a', 'c')) and "
         "empty($dom?frontiers('c'))",
         "true()"},
        /* Self-loop on entry puts entry in its own dominance frontier. */
        {PROLOG
         "graph:dominators({ 'entry': 'entry' }, 'entry')?frontiers('entry')",
         "\"entry\""},
        /* Absent entry vertex returns trivial single-vertex dominator map. */
        {PROLOG
         "let $dom := graph:dominators({ 'a': 'b' }, 'solo') "
         "return ($dom?rpo, empty($dom?idom('solo')), graph:dominates($dom, 'solo', 'solo'))",
         "\"solo\"\ntrue()\ntrue()"},
        /* Post-dominators via transpose. */
        {PROLOG
         "let $cfg := { 'entry': ('then', 'else'), 'then': 'exit', 'else': 'exit', 'exit': () } "
         "let $pdom := graph:dominators(graph:transpose($cfg), 'exit') "
         "return graph:dominates($pdom, 'exit', 'entry')",
         "true()"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state, expect_output(&fixture, cases[case_index]));
    }
    /* Cyclic hand-crafted idom map raises graph:cycle instead of looping. */
    SXML_TEST_EXPECT(
        state,
        expect_error(
            &fixture,
            (error_expectation){
                .query_text =
                    PROLOG "graph:dominates({ 'a': 'b', 'b': 'a' }, 'x', 'a')",
                .expected_local_name = "cycle"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_shortest_path(sxml_test_state *state) {
    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = true}, &fixture) ==
            SXML_STATUS_OK);
    static const query_expectation cases[] = {
        {PROLOG
         "graph:shortest-path({ 'main': ('init', 'run'), 'init': 'alloc', "
         "'run': 'step', 'step': 'alloc' }, 'main', 'alloc')",
         "\"main\"\n\"init\"\n\"alloc\""},
        {PROLOG "graph:shortest-path({ 'a': 'b', 'c': 'd' }, 'a', 'd')", ""},
        {PROLOG "graph:shortest-path({ 'a': 'b' }, 'ghost', 'ghost')",
         "\"ghost\""},
        /* Cycle witness paired with SCC. */
        {PROLOG
         "let $g := { 'a': 'b', 'b': 'c', 'c': 'a' } "
         "return ('a', graph:shortest-path($g, $g('a'), 'a'))",
         "\"a\"\n\"b\"\n\"c\"\n\"a\""},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state, expect_output(&fixture, cases[case_index]));
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_fixpoint(sxml_test_state *state) {
    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = true}, &fixture) ==
            SXML_STATUS_OK);
    static const query_expectation cases[] = {
        /* Forward dataflow around a loop. */
        {PROLOG
         "let $cfg := { 'entry': 'loop', 'loop': ('body', 'exit'), 'body': 'loop' } "
         "let $gen := { 'entry': 'x', 'body': 'y' } "
         "let $out := graph:fixpoint($cfg, {}, fn($v, $cur, $in) { distinct-values(($gen($v), $in?*)) => sort() }) "
         "return deep-equal($out, { 'entry': 'x', 'loop': ('x', 'y'), 'body': ('x', 'y'), 'exit': ('x', 'y') })",
         "true()"},
        /* Backward liveness via graph:transpose. */
        {PROLOG
         "let $cfg := { 'b1': 'b2', 'b2': 'b3', 'b3': () } "
         "let $use := { 'b3': 'r0', 'b2': 'r1' } "
         "let $def := { 'b2': 'r0' } "
         "let $live := graph:fixpoint(graph:transpose($cfg), {}, fn($b, $cur, $succs) { "
         "  distinct-values(($use($b), ($succs?*[not(. = $def($b))]))) => sort() "
         "}) "
         "return deep-equal($live, { 'b1': 'r1', 'b2': 'r1', 'b3': 'r0' })",
         "true()"},
        /* Custom equal option stops when cardinality matches. */
        {PROLOG
         "graph:fixpoint({ 'a': 'b', 'b': 'a' }, { 'a': 1, 'b': 1 }, "
         "  fn($v, $cur, $in) { $cur + 1 }, "
         "  { 'equal': fn($x, $y) { count($x) eq count($y) } })",
         "{\"a\":1,\"b\":1}"},
        /* Explicit empty seeds runs zero iterations and preserves initial. */
        {PROLOG
         "graph:fixpoint({ 'a': 'b' }, { 'a': 42 }, fn($v, $cur, $in) { 99 }, { 'seeds': () })",
         "{\"a\":42,\"b\":()}"},
        /* RPO priority guarantees a 200-node DAG converges in 1 pass (max 200
           iterations, would need O(N^2) in reverse order). */
        {PROLOG
         "let $dag := map:merge((1 to 200) ! map:entry(., if (. < 200) then . + 1 else ())) "
         "let $out := graph:fixpoint($dag, { 1: 1 }, fn($v, $cur, $in) { max(($cur, $in?* ! (. + 1))) }, { 'max-iterations': 200 }) "
         "return $out(200)",
         "200"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state, expect_output(&fixture, cases[case_index]));
    }
    static const error_expectation error_cases[] = {
        /* Diverging step hits max-iterations and raises graph:limit-exceeded. */
        {PROLOG
         "graph:fixpoint({ 'a': 'b', 'b': 'a' }, { 'a': 0, 'b': 0 }, "
         "  fn($v, $cur, $in) { $cur + 1 }, { 'max-iterations': 5 })",
         "limit-exceeded"},
        {PROLOG
         "graph:fixpoint({}, {}, fn($v, $cur, $in) { () }, { 'max-iterations': -1 })",
         "invalid-option"},
        /* Error raised inside $step propagates cleanly without leaking state. */
        {PROLOG
         "graph:fixpoint({ 'a': 'b' }, {}, fn($v, $cur, $in) { error(xs:QName('err:FOER0000'), 'boom') })",
         "FOER0000"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(error_cases);
         case_index += 1) {
        SXML_TEST_EXPECT(state,
                         expect_error(&fixture, error_cases[case_index]));
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_survives_every_allocation_failure(sxml_test_state *state) {
    /* Build an irreducible CFG map once, then sweep every allocation failure
       through sxml_graph_build, predecessors, reachable, scc, dominators,
       shortest-path, and priority ranks, asserting zero leaks on every run. */
    graph_fixture fixture;
    SXML_TEST_REQUIRE(
        state,
        fixture_create(&(fixture_options){.enables_feature = true}, &fixture) ==
            SXML_STATUS_OK);
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    sxml_xquery_query *query = NULL;
    SXML_TEST_REQUIRE(
        state,
        sxml_xquery_query_create(
            fixture_allocator(&fixture),
            &(sxml_xquery_query_configuration){
                .processor = fixture.processor,
                .expression_text = TEXT(
                    "{ 'entry': ('a', 'b'), 'a': ('b', 'c'), 'b': ('a', 'c'), 'c': () }"),
                .source_name = TEXT("oom.xq"),
                .error_record = &error_record},
            &query) == SXML_STATUS_OK);
    sxml_sequence map_sequence = sxml_sequence_empty();
    SXML_TEST_REQUIRE(
        state,
        sxml_xquery_query_evaluate(
            query,
            &(sxml_xquery_evaluation_request){.error_record = &error_record},
            &map_sequence) == SXML_STATUS_OK);
    const sxml_item graph_map = map_sequence.content;

    uint64_t failing_number = 1U;
    for (;;) {
        sxml_counting_allocator *counting = NULL;
        SXML_TEST_REQUIRE(
            state,
            sxml_counting_allocator_create(
                sxml_default_allocator(),
                &(sxml_counting_allocator_configuration){
                    .backing_allocator = sxml_default_allocator(),
                    .failing_allocation_number = failing_number},
                &counting) == SXML_STATUS_OK);
        const sxml_allocator allocator =
            sxml_counting_allocator_as_allocator(counting);
        sxml_graph graph = {0};
        sxml_graph_csr predecessors = {0};
        sxml_graph_vertex_list reachable_list = {0};
        sxml_graph_components components = {0};
        sxml_graph_dominator_tree dominator_tree = {0};
        sxml_graph_vertex_list path_list = {0};
        uint32_t ranks[4] = {0};
        sxml_graph_error graph_error = SXML_GRAPH_ERROR_NONE;

        sxml_status status = sxml_graph_build(
            &(sxml_graph_build_request){.allocator = allocator,
                                        .map_item = graph_map,
                                        .error_record = &error_record,
                                        .graph_error = &graph_error},
            &graph);
        if (status == SXML_STATUS_OK) {
            status = sxml_graph_build_predecessors(&graph, &predecessors);
        }
        if (status == SXML_STATUS_OK) {
            const uint32_t root = 0;
            status = sxml_graph_reachable(
                &graph,
                &(sxml_graph_reachable_request){.roots = &root,
                                                .root_count = 1U,
                                                .order = SXML_GRAPH_ORDER_RPO,
                                                .include_roots = true},
                &reachable_list);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_graph_scc(&graph, &components);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_graph_dominators(&graph, 0U, &dominator_tree);
        }
        if (status == SXML_STATUS_OK) {
            const uint32_t from_vertex = 0;
            const uint32_t to_vertex = 3;
            status = sxml_graph_shortest_path(
                &graph,
                &(sxml_graph_path_request){.from_vertices = &from_vertex,
                                           .from_count = 1U,
                                           .to_vertices = &to_vertex,
                                           .to_count = 1U},
                &path_list);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_graph_compute_priority_ranks(&graph, &predecessors,
                                                       ranks);
        }
        sxml_graph_vertex_list_release(allocator, &path_list);
        sxml_graph_dominator_tree_release(allocator, &dominator_tree);
        sxml_graph_components_release(allocator, &components);
        sxml_graph_vertex_list_release(allocator, &reachable_list);
        sxml_graph_csr_release(allocator, &predecessors);
        sxml_graph_release(&graph);

        const sxml_allocation_counts counts =
            sxml_counting_allocator_read_counts(counting);
        sxml_counting_allocator_destroy(counting);
        SXML_TEST_EXPECT(state, counts.live_allocation_count == 0);
        if (status == SXML_STATUS_OK) {
            break;
        }
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OUT_OF_MEMORY);
        failing_number += 1U;
        SXML_TEST_REQUIRE(state, failing_number < 500U);
    }
    SXML_TEST_EXPECT(state, failing_number > 10U);
    sxml_sequence_release(map_sequence);
    sxml_xquery_query_destroy(query);
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static const sxml_test_case graph_test_cases[] = {
    {.name = "feature_registration_and_absence",
     .function = test_feature_registration_and_absence},
    {.name = "transpose_and_validation",
     .function = test_transpose_and_validation},
    {.name = "reachable", .function = test_reachable},
    {.name = "topological_sort_and_scc",
     .function = test_topological_sort_and_scc},
    {.name = "dominators_and_dominates",
     .function = test_dominators_and_dominates},
    {.name = "shortest_path", .function = test_shortest_path},
    {.name = "fixpoint", .function = test_fixpoint},
    {.name = "survives_every_allocation_failure",
     .function = test_survives_every_allocation_failure},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){
            .name = "graph",
            .cases = graph_test_cases,
            .case_count = SXML_TEST_COUNT(graph_test_cases),
        },
        (sxml_test_command_line){
            .argument_count = argument_count,
            .arguments = arguments,
        });
}
