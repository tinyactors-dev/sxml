/*
 * Tests for include/sxml/xquery.h through the public API alone: queries
 * of the XQ40 test sets compiled, evaluated and serialized with the
 * parameters their prologs declare; output declarations over a parameter
 * document and their errors; external variables and the context value;
 * host declarations against the prolog; library modules; the lifecycle's
 * argument checks; and an allocation-failure loop on compile (D23). Every
 * case checks for leaked cells and allocations.
 *
 * Golden file: tests/xpath_test.c.
 */
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/types.h"
#include "sxml/xdm.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "test_runner.h"

#include <stdalign.h>
#include <string.h>

#define TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

/* ---------------------------------------------------------------- Fixture */

static const char parameters_text[] =
    "<output:serialization-parameters "
    "xmlns:output='http://www.w3.org/2010/xslt-xquery-serialization'>"
    "<output:method value='xml'/><output:indent value='yes'/>"
    "<output:omit-xml-declaration value='no'/></output:serialization-parameters>";

static const char invalid_parameters_text[] =
    "<output:serialization-parameters "
    "xmlns:output='http://www.w3.org/2010/xslt-xquery-serialization'>"
    "<output:indent value='perhaps'/></output:serialization-parameters>";

static const sxml_resource_entry fixture_resources[] = {
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/q/parameters.xml"),
     .content = {.bytes = (const uint8_t *)parameters_text,
                 .byte_count = sizeof(parameters_text) - 1}},
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/q/invalid.xml"),
     .content = {.bytes = (const uint8_t *)invalid_parameters_text,
                 .byte_count = sizeof(invalid_parameters_text) - 1}},
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/q/broken.xml"),
     .content = SXML_BYTE_VIEW_INITIALIZER("<a><b></a>")},
};

static const sxml_resource_entry_view fixture_resource_view = {
    .resource_entries = fixture_resources,
    .resource_entry_count = sizeof(fixture_resources) / sizeof(fixture_resources[0])};

typedef struct fixture {
    sxml_counting_allocator *counting_allocator;
    sxml_processor *processor;
    sxml_output_buffer *output_buffer;
} fixture;

static sxml_allocator fixture_allocator(const fixture *test_fixture) {
    return sxml_counting_allocator_as_allocator(test_fixture->counting_allocator);
}

static sxml_status fixture_create_with_heap_limit(uint64_t failing_allocation_number,
                                                  size_t heap_byte_count, fixture *test_fixture) {
    *test_fixture = (fixture){.counting_allocator = NULL, .processor = NULL, .output_buffer = NULL};
    sxml_status status = sxml_counting_allocator_create(
        sxml_default_allocator(),
        &(sxml_counting_allocator_configuration){.backing_allocator = sxml_default_allocator(),
                                                 .failing_allocation_number =
                                                     failing_allocation_number},
        &test_fixture->counting_allocator);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_allocator allocator = fixture_allocator(test_fixture);
    status = sxml_processor_create(
        allocator,
        &(sxml_processor_configuration){
            .allocator = allocator,
            .limits = {.maximum_item_heap_byte_count = heap_byte_count},
            .resource_resolver = sxml_table_resource_resolver(&fixture_resource_view)},
        &test_fixture->processor);
    if (status == SXML_STATUS_OK) {
        status = sxml_output_buffer_create(
            sxml_default_allocator(),
            &(sxml_output_buffer_configuration){.allocator = sxml_default_allocator(),
                                                .maximum_byte_count = 0},
            &test_fixture->output_buffer);
    }
    return status;
}

static sxml_status fixture_create(uint64_t failing_allocation_number, fixture *test_fixture) {
    return fixture_create_with_heap_limit(failing_allocation_number, 0, test_fixture);
}

/* Destroys the fixture; true when nothing leaked. */
static bool fixture_destroy(fixture *test_fixture) {
    bool has_no_leak = true;
    if (test_fixture->processor != NULL) {
        sxml_item_heap *item_heap = sxml_processor_get_item_heap(test_fixture->processor);
        sxml_item_heap_clear_raised_error(item_heap);
        has_no_leak = sxml_item_heap_read_counts(item_heap).live_cell_count == 0;
    }
    sxml_processor_destroy(test_fixture->processor);
    sxml_output_buffer_destroy(test_fixture->output_buffer);
    if (test_fixture->counting_allocator != NULL) {
        has_no_leak = has_no_leak && sxml_counting_allocator_read_counts(
                                         test_fixture->counting_allocator)
                                             .live_allocation_count == 0;
        sxml_counting_allocator_destroy(test_fixture->counting_allocator);
    }
    return has_no_leak;
}

static sxml_name_identifier fixture_name(const fixture *test_fixture, sxml_byte_view local_name) {
    sxml_name_identifier name = {.index = 0};
    if (sxml_name_pool_intern_name(sxml_processor_get_name_pool(test_fixture->processor),
                                   &(sxml_name_request){.namespace_uri = {.index = 0},
                                                        .local_name = local_name},
                                   &name) != SXML_STATUS_OK) {
        return (sxml_name_identifier){.index = 0};
    }
    return name;
}

static sxml_item make_integer(const fixture *test_fixture, int64_t value) {
    sxml_item item = {.representation = 0};
    if (sxml_atomic_item_make(
            sxml_processor_get_item_heap(test_fixture->processor),
            &(sxml_atomic_item_request){.type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                                        .datum = {.datum_kind = SXML_DATUM_KIND_INTEGER,
                                                  .datum_details = {.integer = value}}},
            &item) != SXML_STATUS_OK) {
        return (sxml_item){.representation = 0};
    }
    return item;
}

/* --------------------------------------------------------------- Running */

/* One query to run and what it gives. */
typedef struct query_run {
    sxml_byte_view expression_text;
    sxml_static_context_configuration static_context;
    sxml_dynamic_context_configuration dynamic_context;
    /* Out: the error record of the failure, and the declared parameters. */
    sxml_error_record error_record;
    sxml_serialization_parameters serialization_parameters;
} query_run;

/* Compiles and evaluates run->expression_text and serializes the result
   with the query's serialization parameters into the fixture's output
   buffer (cleared first). */
static sxml_status run_query(const fixture *test_fixture, query_run *run) {
    memset(&run->error_record, 0, sizeof(run->error_record));
    sxml_output_buffer_clear(test_fixture->output_buffer);
    sxml_xquery_query *query = NULL;
    sxml_status status = sxml_xquery_query_create(
        fixture_allocator(test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture->processor,
                                           .expression_text = run->expression_text,
                                           .source_name = TEXT("test.xq"),
                                           .static_context = run->static_context,
                                           .error_record = &run->error_record},
        &query);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    run->serialization_parameters = sxml_xquery_query_get_serialization_parameters(query);
    sxml_sequence result = sxml_sequence_empty();
    status = sxml_xquery_query_evaluate(
        query,
        &(sxml_xquery_evaluation_request){.dynamic_context = run->dynamic_context,
                                          .error_record = &run->error_record},
        &result);
    if (status == SXML_STATUS_OK) {
        status = sxml_serialize_sequence(
            sxml_processor_get_item_heap(test_fixture->processor),
            &(sxml_serialization_request){.value = result,
                                          .serialization_parameters =
                                              run->serialization_parameters,
                                          .error_record = &run->error_record},
            sxml_output_buffer_as_output_stream(test_fixture->output_buffer));
        sxml_sequence_release(result);
    }
    sxml_xquery_query_destroy(query);
    return status;
}

static bool output_is(const fixture *test_fixture, sxml_byte_view expected) {
    return sxml_byte_view_equals(sxml_output_buffer_get_bytes(test_fixture->output_buffer),
                                 expected);
}

static bool error_code_is(const query_run *run, sxml_byte_view local_name) {
    return sxml_byte_view_equals(run->error_record.code.local_name, local_name);
}

/* ---------------------------------------------------------- Query cases */

/* A query in the manner of an XQ40 test case (named after it) and its
   output by the query's own serialization parameters, or the error code
   it raises. */
typedef struct query_case {
    const char *test_case_name;
    sxml_byte_view expression_text;
    sxml_byte_view expected_output;
    sxml_byte_view expected_error_code;
} query_case;

#define QUERY_VALUE(name, text, output)                                                   \
    {.test_case_name = (name),                                                           \
     .expression_text = SXML_BYTE_VIEW_INITIALIZER(text),                                \
     .expected_output = SXML_BYTE_VIEW_INITIALIZER(output),                              \
     .expected_error_code = {.bytes = NULL, .byte_count = 0}}

#define QUERY_ERROR(name, text, code)                                                     \
    {.test_case_name = (name),                                                           \
     .expression_text = SXML_BYTE_VIEW_INITIALIZER(text),                                \
     .expected_output = {.bytes = NULL, .byte_count = 0},                                \
     .expected_error_code = SXML_BYTE_VIEW_INITIALIZER(code)}

static const query_case query_cases[] = {
    QUERY_VALUE("FLWOR-1", "for $x in 1 to 3 let $y := $x * $x return $y", "1 4 9"),
    QUERY_VALUE("FLWOR-order", "for $x in (3, 1, 2) order by $x descending return $x", "3 2 1"),
    QUERY_VALUE("FLWOR-where-count",
                "for $x in 1 to 10 where $x mod 3 eq 0 count $n return $n * 100 + $x",
                "103 206 309"),
    QUERY_VALUE("group-by", "for $x in (1, 2, 3, 4) group by $odd := $x mod 2 order by $odd "
                            "return sum($x)",
                "6 4"),
    /* 4.13.8: a variable read after group by is the concatenation of its
       values in the group; one nothing reads is not kept (D178). */
    QUERY_VALUE("group-by-outer-let",
                "let $s := (1, 2) let $unread := (1 to 1000) for $x in (1, 1, 2) "
                "group by $x order by $x return count($s)",
                "4 2"),
    QUERY_VALUE("tumbling-window",
                "for tumbling window $w in 1 to 7 start at $s when $s mod 3 eq 1 "
                "return <w>{$w}</w>",
                "<w>1 2 3</w><w>4 5 6</w><w>7</w>"),
    QUERY_VALUE("typeswitch-1",
                "typeswitch (3.5) case xs:integer return 'int' case xs:decimal return 'dec' "
                "default return 'other'",
                "dec"),
    /* XPath 4.0, 3.2.10.1: only records match record types; a map
       becomes one by coercion (D300). */
    QUERY_VALUE("typeswitch-record",
                "let $r as record(a) := {'a': 1} return (typeswitch ($r) case record(b) "
                "return 1 case record(a) return 2 default return 3, typeswitch ({'a': 1}) "
                "case record(*) return 4 case map(*) return 5 default return 6)",
                "2 5"),
    QUERY_VALUE("FunctionDecl-record",
                "declare function local:f($r as record(a)) as record(a, b as xs:integer?) "
                "{ $r }; local:f({'a': 1}) instance of record(a, b as xs:integer?)",
                "true"),
    /* F&O 4.0 has no map:keys-where (the 2026-10-20 draft, 14.4; D300). */
    QUERY_ERROR("map-keys-where", "map:keys-where({}, true#0)", "XPST0017"),
    QUERY_VALUE("switch-1", "switch (2) case 1 return 'one' case 2 return 'two' default return "
                            "'many'",
                "two"),
    QUERY_VALUE("try-catch-1", "try { 1 div 0 } catch err:FOAR0001 { 'caught' }", "caught"),
    QUERY_VALUE("nested-traversal-keeps-order",
                "let $seen := map { 2: true(), 'blocked': true() } "
                "return for $row in [(1, 2, 'blocked'), (3, 1, 4)]?* "
                "for $key in ($row, 2) where not(map:contains($seen, $key)) return $key",
                "1 3 1 4"),
    QUERY_VALUE("fused-traversal-unwinds-partial-results",
                "try { for $row in 1 to 3 return "
                "(for $key in 1 to 3 return "
                "let $sum := $row + $key return if ($sum eq 4) then 1 idiv ($sum - 4) else $sum) "
                "} catch err:FOAR0001 { 'caught' }",
                "caught"),
    QUERY_VALUE("prefix-of-nested-traversal",
                "head(for $row in (1, 0) return for $key in 1 to 3 return 6 idiv ($row * $key))",
                "6"),
    QUERY_VALUE("constructor-1", "<a b='{1 + 1}'>{'text', <c/>}</a>",
                "<a b=\"2\">text<c/></a>"),
    QUERY_VALUE("constructor-computed", "element e { attribute x { 'y' }, text { 'z' } }",
                "<e x=\"y\">z</e>"),
    QUERY_VALUE("string-constructor", "let $n := 3 return ``[n=`{$n}`!]``", "n=3!"),
    QUERY_VALUE("VarDecl-1", "declare variable $x := 7; declare variable $y := $x * 6; $y",
                "42"),
    QUERY_VALUE("FunctionDecl-1",
                "declare function local:fact($n as xs:integer) as xs:integer { if ($n le 1) "
                "then 1 else $n * local:fact($n - 1) }; local:fact(10)",
                "3628800"),
    QUERY_VALUE("FunctionDecl-defaults",
                "declare function local:greet($name, $greeting := 'Hello') { $greeting || ', ' "
                "|| $name }; local:greet('you'), local:greet('me', 'Hi')",
                "Hello, you Hi, me"),
    QUERY_VALUE("NamespaceDecl-1",
                "declare namespace p = 'http://example.com/p'; <p:a/> ! namespace-uri(.)",
                "http://example.com/p"),
    QUERY_VALUE("DefaultNamespaceDecl-1",
                "declare default element namespace 'http://example.com/d'; <a/>",
                "<a xmlns=\"http://example.com/d\"/>"),
    QUERY_VALUE("BoundarySpaceDecl-1", "declare boundary-space preserve; <a> <b/> </a>",
                "<a> <b/> </a>"),
    QUERY_VALUE("ContextValueDecl-1", "declare context value := 5; . * 2", "10"),
    QUERY_VALUE("item-type-decl",
                "declare namespace my = 'http://my'; declare type my:int as xs:integer; 3 "
                "instance of my:int",
                "true"),
    QUERY_VALUE("generate-positions",
                "generate(1, fn($value, $position) { if ($position lt 5) { $value + $position } })",
                "1 2 4 7 11"),
    QUERY_VALUE("generate-single-item-slices",
                "let $input := (1, 2, 3) return generate(subsequence($input, 1, 1), "
                "fn($value) { subsequence($input, $value + 1, 1) })",
                "1 2 3"),
    QUERY_VALUE("generate-bounded-predicate",
                "generate(1, fn { if (. lt 8) then . + 1 else error() })[6 to 8]", "6 7 8"),
    QUERY_VALUE("generate-bounded-consumers",
                "let $step := fn { if (. lt 8) then . + 1 else error() } return ("
                "slice(generate(1, $step), 2, 8, 3), subsequence(generate(1, $step), 7, 2), "
                "starts-with-subsequence(generate(1, $step), 1 to 8))",
                "2 5 8 7 8 true"),
    QUERY_VALUE("generate-runtime-bounded-consumers",
                "declare function local:prefix($n as xs:integer) { "
                "let $step := fn { if (. lt $n) then . + 1 else error() } "
                "return (subsequence(generate(1, $step), 1, $n), "
                "slice(generate(1, $step), 0, $n, 2), slice(generate(1, $step), $n, 0, -2), "
                "items-at(generate(1, $step), ($n, 1)), "
                "starts-with-subsequence(generate(1, $step), 1 to $n)) }; local:prefix(4)",
                "1 2 3 4 1 3 4 2 4 1 true"),
    QUERY_VALUE("generate-runtime-predicates",
                "declare variable $limit := 3; "
                "let $take := fn($n as xs:integer) { "
                "let $step := fn { if (. lt $n + 1) then . + 1 else error() } "
                "return (generate(1, $step)[1 to ($n + 1)], generate(1, $step)[$n + 1], "
                "generate(1, $step)[position() le $n + 1], "
                "generate(1, $step)[position() le $limit]) } return $take($limit)",
                "1 2 3 4 4 1 2 3 4 1 2 3"),
    QUERY_VALUE("generate-runtime-named-reference",
                "let $take := fn($n as xs:integer) { "
                "let $generator := generate#2 "
                "let $values := $generator(1, fn { if (. lt $n) then . + 1 else error() }) "
                "return $values[1 to $n] } return $take(3)",
                "1 2 3"),
    QUERY_VALUE("generate-runtime-empty-prefix",
                "let $take := fn($n as xs:integer) { "
                "(subsequence(generate(1, fn { error() }), 1, $n), "
                "generate(1, fn { error() })[1 to $n]) } return $take(0)", ""),
    QUERY_VALUE("generate-multiply-read-finite-value",
                "declare function local:take($n as xs:integer) { "
                "let $source := generate(1, fn { if (. lt 4) then . + 1 else () }) "
                "return (subsequence($source, 1, $n), count($source)) }; local:take(2)",
                "1 2 4"),
    QUERY_VALUE("deferred-filter-empty-input",
                "declare function local:empty() { () }; local:empty()[error()]", ""),
    QUERY_ERROR("generate-error-within-runtime-prefix",
                "let $take := fn($n as xs:integer) { "
                "subsequence(generate(1, fn { error(#err:FOER0000) }), 1, $n) } return $take(2)",
                "FOER0000"),
    QUERY_VALUE("cursor-prefix-comparison-stops-at-mismatch",
                "(starts-with-subsequence(generate(0, fn { error() }), (1, 2)), "
                "starts-with-subsequence(generate(1, fn { if (. eq 1) then 2 else error() }), "
                "(1, 3, 4), fn($left, $right) { $left eq $right }))", "false false"),
    QUERY_VALUE("cursor-named-producer-stops-at-mismatch",
                "let $generate := generate#2 return "
                "starts-with-subsequence($generate(0, fn { error() }), (1, 2))", "false"),
    QUERY_VALUE("cursor-prefix-comparison-ends",
                "(starts-with-subsequence(generate(1, fn { error() }), ()), "
                "starts-with-subsequence(generate(1, fn { () }), (1, 2)), "
                "starts-with-subsequence(generate(1, fn { error() }), 1))", "true false true"),
    QUERY_VALUE("cursor-slices-stop-at-last-selection",
                "(slice(generate(1, fn { if (. lt 5) then . + 1 else error() }), 1, 6, 2), "
                "slice(generate(1, fn { . + 1 }), 6, 2, -2), "
                "subsequence(generate(1, fn { () }), 4, 2))", "1 3 5 6 4 2"),
    QUERY_VALUE("cursor-for-each-stops-at-head",
                "head(for-each(generate(1, fn { error() }), fn { . }))", "1"),
    QUERY_VALUE("cursor-for-each-flattens-action-results",
                "let $prefix := fn($length) { subsequence("
                "for-each(generate(1, fn { if (. lt 3) then . + 1 else error() }), "
                "fn($value, $position) { if ($value ge 2) { ($value, -$position) } }), "
                "1, $length) } return $prefix(3)", "2 -2 3"),
    QUERY_VALUE("cursor-for-each-source-error-unwinds",
                "try { subsequence(for-each(generate(1, fn { error() }), fn { . }), 1, 2) } "
                "catch err:FOER0000 { 'caught' }", "caught"),
    QUERY_VALUE("cursor-filter-stops-at-head",
                "head(filter(generate(1, fn { error() }), fn { true() }))", "1"),
    QUERY_VALUE("cursor-filter-composes-with-for-each",
                "head(filter(for-each(generate(1, fn { error() }), fn { (., . + 1) }), "
                "fn($value, $position) { $value eq 2 and $position eq 2 }))", "2"),
    QUERY_VALUE("cursor-scan-stops-at-take-while",
                "take-while(scan(1 to 100, 0, fn($total, $next) { "
                "if ($next le 3) then $total + $next else error() }), fn { ?1 lt 6 })?1", "0 1 3"),
    QUERY_VALUE("nested-cursors-stop-together",
                "take-while(scan(generate(1, fn { if (. lt 3) then . + 1 else error() }), "
                "0, fn($total, $next) { $total + $next }), fn { ?1 lt 6 })?1", "0 1 3"),
    QUERY_VALUE("nested-cursor-error-unwinds",
                "(try { take-while(scan(generate(1, fn { error() }), 0, "
                "fn($total, $next) { $total + $next }), fn { true() })?1 } "
                "catch err:FOER0000 { 'caught' }, generate(1, fn { . + 1 })[4])", "caught 4"),
    QUERY_VALUE("cursor-comparator-error-releases-suspended-producer",
                "try { starts-with-subsequence(generate(1, fn { . + 1 }), (1, 2), "
                "fn { error() }) } catch err:FOER0000 { 'caught' }", "caught"),
    QUERY_VALUE("cursor-scan-output-can-be-shared",
                "let $result := scan(generate(1, fn { if (. lt 3) { . + 1 } }), 0, "
                "fn($total, $next) { $total + $next }) return (count($result), $result?1)",
                "4 0 1 3 6"),
    QUERY_VALUE("scan-initial-item-without-action",
                "head(scan(generate(1, fn { error() }), 42, fn { error() }))?1", "42"),
    QUERY_VALUE("string-hash-join-order-and-numeric-fallback",
                "let $rows := for $i in 1 to 20 return "
                "element row {attribute k {if ($i le 10) then '2' else '1'}, attribute p {$i}} "
                "let $probes := [(), ('1', '2', '1'), 2, '1', 'none'] "
                "for $i in 1 to 5 let $probe := $probes($i) "
                "return concat('[', string-join($rows[@k = $probe]/@p, ','), ']')",
                "[] [1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20] "
                "[1,2,3,4,5,6,7,8,9,10] [11,12,13,14,15,16,17,18,19,20] []"),
    QUERY_VALUE("update-detached-bottom-up",
                "let $input := <a><x><x>1</x></x></a> "
                "return ($input, update($input, fn { .//x }, {'replace-value': fn { "
                "if (empty(parent::node())) then string(.) || 'x' else error() }}))",
                "<a><x><x>1</x></x></a><a><x>1xx</x></a>"),
    QUERY_VALUE("update-keyed-root-and-repeat",
                "let $input := jtree({'book': {'note': 1}})/book "
                "let $update := update#3 "
                "let $renamed := $update($input, fn { ./note }, {'rename': 'memo'}) "
                "let $result := $update($renamed, fn { ./memo }, {'replace-value': 2}) "
                "return (empty($result/parent::node()), jkey($result), $result/memo ! jvalue(.))",
                "true book 2"),
    QUERY_VALUE("update-processing-instruction-whitespace",
                "update(<a><?target original?></a>, fn { processing-instruction() }, "
                "{'replace-value': '  spaced'}) ! string(processing-instruction())",
                "  spaced"),
    QUERY_VALUE("update-element-types",
                "declare construction preserve; "
                "let $r := update(<a><keep/><change/></a>, fn { ./change }, {'rename': #changed}) "
                "return ($r instance of element(a, xs:untyped), "
                "$r/keep instance of element(keep, xs:anyType), "
                "$r/changed instance of element(changed, xs:untyped))",
                "true true true"),
    QUERY_ERROR("update-synthetic-item",
                "update(jtree([1]), fn { */item::node() }, {'delete': ()})", "FOUP0003"),
    QUERY_ERROR("update-duplicate-map-key",
                "update({'a': 1, 'b': 2}, fn { * }, {'rename': 'duplicate'})", "FOUP0004"),
    QUERY_ERROR("VarDecl-circular", "declare variable $a := $b; declare variable $b := $a; $a",
                "XQDY0054"),
    QUERY_ERROR("FunctionDecl-duplicate",
                "declare function local:f() { 1 }; declare function local:f() { 2 }; 1",
                "XQST0034"),
    QUERY_ERROR("Prolog-syntax", "declare variable $x := ; 1", "XPST0003"),
};

static void test_queries_round_trip(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_EXPECT(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    for (size_t case_index = 0; case_index < sizeof(query_cases) / sizeof(query_cases[0]);
         case_index += 1) {
        const query_case *current = &query_cases[case_index];
        query_run run = {.expression_text = current->expression_text};
        const sxml_status status = run_query(&test_fixture, &run);
        const bool passed = current->expected_error_code.byte_count > 0
                                ? status != SXML_STATUS_OK &&
                                      error_code_is(&run, current->expected_error_code)
                                : status == SXML_STATUS_OK &&
                                      output_is(&test_fixture, current->expected_output);
        (void)sxml_test_record_check(state, (sxml_test_check){.passed = passed,
                                                              .expression =
                                                                  current->test_case_name,
                                                              .file_name = __FILE__,
                                                              .line_number = __LINE__});
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_cursor_high_position_under_heap_limit(sxml_test_state *state) {
    fixture test_fixture;
    const sxml_status status = fixture_create_with_heap_limit(0, (size_t)1024U * 1024U, &test_fixture);
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
    if (status == SXML_STATUS_OK) {
        query_run run = {.expression_text = TEXT("generate(1, fn { . + 1 })[1000000]")};
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1000000")));
        run.expression_text = TEXT("slice(generate(1, fn { . + 1 }), 100002, 99998, -2)");
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("100002 100000 99998")));
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* ------------------------------------------------- Output declarations */

static void test_output_declarations_give_serialization_parameters(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_EXPECT(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    /* No declaration: XQuery's defaults (5.22.1), method xml. */
    query_run run = {.expression_text = TEXT("<a/>")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, run.serialization_parameters.serialization_method ==
                                SXML_SERIALIZATION_METHOD_XML);
    SXML_TEST_EXPECT(state, run.serialization_parameters.indent == SXML_SERIALIZATION_FLAG_DEFAULT);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("<a/>")));
    /* The predeclared output prefix and a rebound one. */
    run.expression_text = TEXT(
        "declare namespace s = 'http://www.w3.org/2010/xslt-xquery-serialization'; "
        "declare option output:method 'json'; declare option output:indent 'no'; "
        "declare option s:item-separator '|'; map { 'a': [1, true()] }");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, run.serialization_parameters.serialization_method ==
                                SXML_SERIALIZATION_METHOD_JSON);
    SXML_TEST_EXPECT(state, run.serialization_parameters.indent == SXML_SERIALIZATION_FLAG_NO);
    SXML_TEST_EXPECT(state, run.serialization_parameters.has_item_separator);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("{\"a\":[1,true]}")));
    /* Text and HTML methods; options outside the serialization namespace
       and unprefixed ones (the XQuery namespace) are ignored. */
    run.expression_text = TEXT("declare option output:method 'text'; declare option "
                               "local:anything 'x'; declare option unknown 'y'; <a>x<b>y</b></a>");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("xy")));
    run.expression_text = TEXT("declare option output:method 'html'; declare option "
                               "output:html-version '5'; <p>a<br/></p>");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, run.serialization_parameters.serialization_method ==
                                SXML_SERIALIZATION_METHOD_HTML);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("<p>a<br></p>")));
    /* QName lists take the default element namespace (D106). */
    run.expression_text = TEXT("declare default element namespace 'http://example.com/d'; "
                               "declare option output:cdata-section-elements 'a'; <a>x</a>");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state,
                     run.serialization_parameters.cdata_section_elements.element_name_count == 1);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
                                      TEXT("<a xmlns=\"http://example.com/d\"><![CDATA[x]]></a>")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_parameter_document_is_under_declarations(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_EXPECT(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT("declare option output:parameter-document 'parameters.xml'; "
                                "declare option output:indent 'no'; <a><b/></a>"),
        .static_context = {.static_base_uri = TEXT("http://example.com/q/query.xq")}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    /* indent from the declaration, omit-xml-declaration from the document. */
    SXML_TEST_EXPECT(state, run.serialization_parameters.indent == SXML_SERIALIZATION_FLAG_NO);
    SXML_TEST_EXPECT(state, run.serialization_parameters.omit_xml_declaration ==
                                SXML_SERIALIZATION_FLAG_NO);
    SXML_TEST_EXPECT(state,
                     output_is(&test_fixture, TEXT("<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                                                   "<a><b/></a>")));
    /* A base URI declaration moves the document's base. */
    run.static_context.static_base_uri = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    run.expression_text = TEXT("declare base-uri 'http://example.com/q/'; declare option "
                               "output:parameter-document 'parameters.xml'; 1");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, run.serialization_parameters.indent == SXML_SERIALIZATION_FLAG_YES);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_output_declaration_errors_are_static(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_EXPECT(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    static const char *const cases[][2] = {
        {"declare option output:indent 'perhaps'; 1", "SEPM0016"},
        {"declare option output:method 'pdf'; 1", "SEPM0016"},
        {"declare option output:standalone 'maybe'; 1", "SEPM0016"},
        {"declare option output:encoding 'EBCDIC'; 1", "SESU0007"},
        {"declare option output:no-such-parameter 'x'; 1", "XQST0109"},
        {"declare option output:use-character-maps 'x'; 1", "XQST0109"},
        {"declare option output:indent 'yes'; declare option output:indent 'no'; 1", "XQST0110"},
        {"declare option output:parameter-document 'missing.xml'; 1", "XQST0119"},
        {"declare option output:parameter-document 'broken.xml'; 1", "XQST0119"},
        {"declare option output:parameter-document 'invalid.xml'; 1", "XQST0115"},
    };
    for (size_t case_index = 0; case_index < sizeof(cases) / sizeof(cases[0]); case_index += 1) {
        query_run run = {
            .expression_text = sxml_byte_view_from_c_string(cases[case_index][0]),
            .static_context = {.static_base_uri = TEXT("http://example.com/q/query.xq")}};
        const sxml_status status = run_query(&test_fixture, &run);
        (void)sxml_test_record_check(
            state,
            (sxml_test_check){
                .passed = status == SXML_STATUS_STATIC_ERROR &&
                          error_code_is(&run, sxml_byte_view_from_c_string(cases[case_index][1])) &&
                          run.error_record.diagnostic.location.line_number == 1,
                .expression = cases[case_index][0],
                .file_name = __FILE__,
                .line_number = __LINE__});
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* --------------------------------------------- Variables and context */

static void test_external_variables_and_context_value(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_EXPECT(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_variable_binding bindings[] = {
        {.variable_name = fixture_name(&test_fixture, TEXT("x")),
         .value = sxml_sequence_from_item(make_integer(&test_fixture, 20))},
    };
    query_run run = {
        .expression_text = TEXT("declare variable $x external; declare variable $y external := "
                                "1; declare context value as xs:integer external; $x + $y + ."),
        .dynamic_context = {.has_context_value = true,
                            .context_value =
                                sxml_sequence_from_item(make_integer(&test_fixture, 300)),
                            .variable_bindings = {.variable_bindings = bindings,
                                                  .variable_binding_count = 1}}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("321")));
    /* Without the context value: XPDY0002; of the wrong type: XPTY0004. */
    run.dynamic_context.has_context_value = false;
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPDY0002")));
    run.expression_text = TEXT("declare variable $z external; $z");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPDY0002")));
    /* A host declaration is in scope; declaring it again is XQST0049. */
    const sxml_variable_declaration declarations[] = {
        {.variable_name = bindings[0].variable_name,
         .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                           .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}},
    };
    run.static_context.variable_declarations = (sxml_variable_declaration_view){
        .variable_declarations = declarations, .variable_declaration_count = 1};
    run.expression_text = TEXT("$x * 2");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("40")));
    run.expression_text = TEXT("declare variable $x := 1; $x");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_STATIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XQST0049")));
    sxml_sequence_release(bindings[0].value);
    sxml_sequence_release(run.dynamic_context.context_value);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_library_module_is_not_a_query(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_EXPECT(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT("module namespace m = 'http://example.com/m'; "
                                             "declare function m:f() { 1 };")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_STATIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPST0003")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* ------------------------------------------------------------ Lifecycle */

static void test_query_lifecycle_checks_its_arguments(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_EXPECT(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    sxml_memory_requirements requirements = {.byte_count = 0, .alignment = 1};
    SXML_TEST_EXPECT(state, sxml_xquery_query_memory_requirements(
                                &(sxml_xquery_query_configuration){.processor = NULL},
                                &requirements) == SXML_STATUS_INVALID_ARGUMENT);
    const sxml_xquery_query_configuration configuration = {
        .processor = test_fixture.processor, .expression_text = TEXT("1 + 1")};
    SXML_TEST_EXPECT(state, sxml_xquery_query_memory_requirements(&configuration, &requirements) ==
                                SXML_STATUS_OK);
    /* Initialize on caller memory. */
    alignas(max_align_t) uint8_t memory[512];
    SXML_TEST_EXPECT(state, requirements.byte_count <= sizeof(memory));
    sxml_xquery_query *query = NULL;
    SXML_TEST_EXPECT(state, sxml_xquery_query_initialize(
                                (sxml_memory_view){.bytes = memory, .byte_count = 1},
                                &configuration, &query) == SXML_STATUS_INSUFFICIENT_MEMORY);
    SXML_TEST_EXPECT(state,
                     sxml_xquery_query_initialize(
                         (sxml_memory_view){.bytes = memory, .byte_count = sizeof(memory)},
                         &configuration, &query) == SXML_STATUS_OK);
    sxml_sequence result = sxml_sequence_empty();
    SXML_TEST_EXPECT(state, sxml_xquery_query_evaluate(query, NULL, &result) ==
                                SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state,
                     sxml_xquery_query_evaluate(query, &(sxml_xquery_evaluation_request){.error_record = NULL},
                                                &result) == SXML_STATUS_OK);
    sxml_sequence_release(result);
    sxml_xquery_query_finalize(query);
    sxml_xquery_query_finalize(NULL);
    sxml_xquery_query_destroy(NULL);
    /* Identifiers from no processor's pool. */
    const sxml_namespace_binding foreign[] = {
        {.namespace_prefix = {.index = 100000}, .namespace_uri = {.index = 100000}}};
    sxml_xquery_query_configuration invalid = configuration;
    invalid.static_context.namespace_bindings =
        (sxml_namespace_binding_view){.namespace_bindings = foreign, .namespace_binding_count = 1};
    SXML_TEST_EXPECT(state, sxml_xquery_query_create(fixture_allocator(&test_fixture), &invalid,
                                                     &query) == SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* Compiles and runs one query with allocation failing_number failing. */
static sxml_status run_with_failure(sxml_test_state *state, uint64_t failing_number) {
    fixture test_fixture;
    sxml_status status = fixture_create(failing_number, &test_fixture);
    if (status == SXML_STATUS_OK) {
        query_run run = {
            .expression_text = TEXT(
                "declare namespace p = 'http://example.com/p'; "
                "declare option output:parameter-document 'parameters.xml'; "
                "declare option output:indent 'no'; "
                "declare variable $n := 3; "
                "declare function local:twice($x) { 2 * $x }; "
                "<p:r>{for $i in 1 to $n return local:twice($i)}</p:r>"),
            .static_context = {.static_base_uri = TEXT("http://example.com/q/query.xq")}};
        status = run_query(&test_fixture, &run);
        if (status == SXML_STATUS_OK) {
            SXML_TEST_EXPECT(state, output_is(&test_fixture,
                                              TEXT("<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                                                   "<p:r xmlns:p=\"http://example.com/p\">2 4 "
                                                   "6</p:r>")));
        }
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
    return status;
}

static void test_compile_survives_every_allocation_failure(sxml_test_state *state) {
    sxml_status status = SXML_STATUS_OUT_OF_MEMORY;
    uint64_t failing_number = 1;
    for (; status != SXML_STATUS_OK && failing_number < 100000; failing_number += 1) {
        status = run_with_failure(state, failing_number);
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OK || status == SXML_STATUS_OUT_OF_MEMORY);
        if (status != SXML_STATUS_OK && status != SXML_STATUS_OUT_OF_MEMORY) {
            break;
        }
    }
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, failing_number > 10);
}

/* ------------------------------------------------------ XML 1.1 text */

/* Query text read by XML 1.1's rules (reads_query_text_as_xml_1_1, D275),
   and the same text by XML 1.0's (the default). */
typedef struct xml_version_case {
    const char *expression_text;
    const char *xml_1_1_output;
    const char *xml_1_0_error_code;
} xml_version_case;

static const xml_version_case xml_version_cases[] = {
    /* Character references to C0 controls (XML 1.1, [2] Char). */
    {"string-to-codepoints('&#1;&#x1F;')", "1 31", "XQST0090"},
    /* NEL and LINE SEPARATOR are line ends (XML 1.1, 2.11). */
    {"string-to-codepoints('a\xC2\x85" "b\xE2\x80\xA8" "c\r\xC2\x85" "d')", "97 10 98 10 99 10 100",
     NULL},
    /* xmlns:p="" undeclares p (XML Names 1.1). */
    {"<a xmlns:p='urn:p'><b xmlns:p=''/></a>/b ! in-scope-prefixes(.) => sort()", "xml",
     "XQST0085"},
    {"<a xmlns:p='urn:p'><b xmlns:p='' p:c=''/></a>", NULL, "XQST0085"},
};

static void test_xml_1_1_query_text(sxml_test_state *state) {
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(xml_version_cases);
         case_index += 1) {
        const xml_version_case *current = &xml_version_cases[case_index];
        for (int version = 0; version < 2; version += 1) {
            fixture test_fixture;
            sxml_status status = fixture_create(0, &test_fixture);
            const bool reads_xml_1_1 = version == 1;
            if (status == SXML_STATUS_OK && reads_xml_1_1) {
                const sxml_allocator allocator = fixture_allocator(&test_fixture);
                sxml_processor_destroy(test_fixture.processor);
                test_fixture.processor = NULL;
                status = sxml_processor_create(
                    allocator,
                    &(sxml_processor_configuration){.allocator = allocator,
                                                    .reads_query_text_as_xml_1_1 = true},
                    &test_fixture.processor);
            }
            query_run run = {.expression_text = {.bytes = (const uint8_t *)current->expression_text,
                                                 .byte_count = strlen(current->expression_text)}};
            if (status == SXML_STATUS_OK) {
                status = run_query(&test_fixture, &run);
            }
            bool passed = false;
            if (reads_xml_1_1 && current->xml_1_1_output != NULL) {
                passed = status == SXML_STATUS_OK &&
                         output_is(&test_fixture,
                                   (sxml_byte_view){
                                       .bytes = (const uint8_t *)current->xml_1_1_output,
                                       .byte_count = strlen(current->xml_1_1_output)});
            } else if (reads_xml_1_1) {
                /* p is undeclared: p:c has no namespace (XPST0081). */
                passed = status != SXML_STATUS_OK && error_code_is(&run, TEXT("XPST0081"));
            } else if (current->xml_1_0_error_code != NULL) {
                passed = status != SXML_STATUS_OK &&
                         error_code_is(&run,
                                       (sxml_byte_view){
                                           .bytes = (const uint8_t *)current->xml_1_0_error_code,
                                           .byte_count = strlen(current->xml_1_0_error_code)});
            } else {
                /* XML 1.0: NEL and LINE SEPARATOR are characters. */
                passed = status == SXML_STATUS_OK &&
                         output_is(&test_fixture, TEXT("97 133 98 8232 99 10 133 100"));
            }
            (void)sxml_test_record_check(state, (sxml_test_check){.passed = passed,
                                                                  .expression =
                                                                      current->expression_text,
                                                                  .file_name = __FILE__,
                                                                  .line_number = __LINE__});
            SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
        }
    }
}

static void test_register_report_and_fallback(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view expression = TEXT(
        "declare option output:method 'text'; "
        "string-join(for $row in /catalog/rows/row "
        "where xs:decimal($row/amount) ge 42 "
        "return concat($row/item/@code, '|', $row/customer/@id, '|', $row/amount), "
        "codepoints-to-string(10))");
    sxml_xquery_query *query = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = expression}, &query) == SXML_STATUS_OK);
    char plan[1024] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(query, (sxml_memory_view){0}, &size) ==
                              SXML_STATUS_CAPACITY_EXCEEDED);
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(query,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1}, &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "0 OpenPath c0 <- /catalog/rows/row") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "4 DecimalGE t0 >= 42") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "5 JumpFalse p0 -> 2\n6 ReadField r0/item/@code") != NULL);
    sxml_xquery_query_destroy(query);

    const struct {
        sxml_byte_view document;
        sxml_byte_view output;
        sxml_byte_view error;
    } tests[] = {
        {TEXT("<catalog><rows><row><customer id='a'/></row></rows></catalog>"),
         TEXT(""), {0}},
        {TEXT("<catalog><rows><row><amount>41.9</amount><customer id='a'/>"
              "<customer id='b'/></row><row><amount>0042.00</amount><item code='c'/>"
              "<customer id='d'/></row><row><amount>50</amount></row></rows></catalog>"),
         TEXT("c|d|0042.00\n||50"), {0}},
        {TEXT("<catalog><rows><row><amount>+42.00</amount><item code='e'/>"
              "<customer id='f'/></row></rows></catalog>"), TEXT("e|f|+42.00"), {0}},
        {TEXT("<catalog><rows><row><amount>42</amount><customer id='a'/>"
              "<customer id='b'/></row></rows></catalog>"), TEXT("|ab|42"), {0}},
        {TEXT("<catalog><rows><row><amount>oops</amount></row></rows></catalog>"),
         {0}, TEXT("FORG0001")},
        {TEXT("<catalog><rows><row><amount>42</amount><amount>43</amount></row></rows></catalog>"),
         {0}, TEXT("XPTY0004")},
    };
    for (size_t test_index = 0; test_index < SXML_TEST_COUNT(tests); ++test_index) {
        sxml_item document;
        SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
            test_fixture.processor, &(sxml_xml_parse_request){.input = tests[test_index].document},
            &document) == SXML_STATUS_OK);
        query_run run = {.expression_text = expression, .dynamic_context = {
            .has_context_value = true, .context_value = sxml_sequence_from_item(document)}};
        const sxml_status status = run_query(&test_fixture, &run);
        if (tests[test_index].error.byte_count == 0) {
            SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
            SXML_TEST_EXPECT(state, output_is(&test_fixture, tests[test_index].output));
        } else {
            SXML_TEST_EXPECT(state, status != SXML_STATUS_OK);
            SXML_TEST_EXPECT(state, error_code_is(&run, tests[test_index].error));
        }
        sxml_item_release(document);
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_register_keyed_and_scalar_plans(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    sxml_item document;
    SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
        test_fixture.processor, &(sxml_xml_parse_request){.input = TEXT(
            "<site><regions><r><item><location>z</location></item>"
            "<item/><item><location/></item><item><location>a</location></item>"
            "</r></regions><people><person id='a'/><person id=''/><person/><person id='b'/>"
            "</people><ways><way id='split'><tag k='highway'/><tag v='primary'/></way>"
            "<way id='empty'><tag k='highway' v=''/></way>"
            "<way id='a'><tag v='primary'/><tag k='highway' v='primary'/></way>"
            "<way id='b'><tag k='highway' v='primary'/></way>"
            "<way id='c'><tag k='highway' v='primary'/></way></ways>"
            "<closed_auctions><closed_auction><buyer person='a'/><buyer person='a'/>"
            "<buyer person='b'/></closed_auction><closed_auction><buyer person=''/></closed_auction>"
            "</closed_auctions></site>")}, &document) == SXML_STATUS_OK);
    const struct {
        sxml_byte_view query;
        const char *instruction;
        sxml_byte_view expected;
    } tests[] = {
        {TEXT("declare option output:method 'text'; "
              "string-join(for $item in /site/regions/*/item "
              "group by $key := string($item/location) order by $key "
              "return concat($key, '|', count($item)), codepoints-to-string(10))"),
         "HashCount", TEXT("|2\na|1\nz|1")},
        {TEXT("declare option output:method 'text'; "
              "let $sales := /site/closed_auctions/closed_auction "
              "return string-join(for $person in /site/people/person "
              "let $matches := $sales[buyer/@person = $person/@id] "
              "return concat($person/@id, '|', count($matches)), codepoints-to-string(10))"),
         "LookupCount", TEXT("a|1\n|1\n|0\nb|1")},
        {TEXT("declare option output:method 'text'; count(/site/regions/*/item)"),
         "OpenReduction count", TEXT("4")},
        {TEXT("declare option output:method 'text'; "
              "count(for $region in /site/regions/* return $region/item)"),
         "Next c1 -> r1", TEXT("4")},
        {TEXT("declare option output:method 'text'; "
              "empty(/site/regions/* ! missing)"),
         "Next c1 -> r1", TEXT("true")},
        {TEXT("declare option output:method 'text'; count(/site/people/person[@id = ''])"),
         "AttributeTally", TEXT("1")},
        {TEXT("declare option output:method 'text'; empty(/site/people/person[@id = 'none'])"),
         "OpenReduction empty", TEXT("true")},
        {TEXT("declare option output:method 'text'; "
              "string-join(/site/ways/way[tag[@k = 'highway'][@v = 'primary']]"
              "[position() le 2]/@id ! string(.), ',')"),
         "ChildWitnessPrefix", TEXT("a,b")},
        {TEXT("declare option output:method 'text'; "
              "count(/site/ways/way[tag[@k = 'highway'][@v = 'none']][position() le 2])"),
         "ChildWitnessPrefix", TEXT("0")},
        {TEXT("declare default collation 'http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive'; "
              "declare option output:method 'text'; count(/site/people/person[@id = 'A'])"),
         "Ordinary IR", TEXT("1")},
    };
    for (size_t test_index = 0; test_index < SXML_TEST_COUNT(tests); ++test_index) {
        sxml_xquery_query *compiled = NULL;
        SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
            fixture_allocator(&test_fixture),
            &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                .expression_text = tests[test_index].query}, &compiled) == SXML_STATUS_OK);
        char plan[1024] = {0};
        size_t size = 0;
        SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
            (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
            &size) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, strstr(plan, tests[test_index].instruction) != NULL);
        sxml_xquery_query_destroy(compiled);
        query_run run = {.expression_text = tests[test_index].query, .dynamic_context = {
            .has_context_value = true, .context_value = sxml_sequence_from_item(document)}};
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&test_fixture, tests[test_index].expected));
    }
    sxml_item_release(document);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_recursive_function_and_fallback(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
#define SCORE_DECLARATION \
    "declare function local:score($node, $active) { " \
    "  let $mode := xs:integer($node/@mode) " \
    "  let $enabled := if ($mode eq 0) then $active else $mode eq 1 " \
    "  let $value := if ($enabled) then xs:integer($node/@value) else 0 " \
    "  return $value + sum(for $child in $node/entry return local:score($child, $enabled)) " \
    "}; "
    const sxml_byte_view query = TEXT(SCORE_DECLARATION
        "let $f := local:score#2, $root := parse-xml('<entry mode=''1'' value=''7''>"
        "<entry mode=''0'' value=''6''/><entry mode=''2'' value=''ignored''>"
        "<entry mode=''1'' value=''5''/></entry><other mode=''1'' value=''99''/>"
        "</entry>')/entry return ($f($root, false()), local:score($root, true()))");
    sxml_xquery_query *compiled = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = query},
        &compiled) == SXML_STATUS_OK);
    char plan[1024] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "SumChildren") != NULL);
    sxml_xquery_query_destroy(compiled);
    query_run run = {.expression_text = query};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("18 18")));

    run.expression_text = TEXT(SCORE_DECLARATION
        "local:score(parse-xml(string-join((for $i in 1 to 25 return '<entry mode=''1'' value=''1''>', "
        "for $i in 1 to 25 return '</entry>'), ''))/entry, false())");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("25")));

    run.expression_text = TEXT(SCORE_DECLARATION
        "local:score(<entry mode='1' value='9223372036854775807'><entry mode='0' value='1'/></entry>, false())");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("9223372036854775808")));

    run.expression_text = TEXT(SCORE_DECLARATION
        "local:score(<entry mode='1'><entry mode='1' value='malformed'/></entry>, false())");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FORG0001")));
#undef SCORE_DECLARATION
    run.expression_text = TEXT(
        "declare function local:units($node as element()) as xs:integer { "
        "let $units := xs:integer($node/@units) return $units * 2 + "
        "sum(for $child in $node/part return local:units($child)) }; "
        "local:units(<part units='5'><part units='9'/><part units='2'/></part>)");
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = run.expression_text},
        &compiled) == SXML_STATUS_OK);
    memset(plan, 0, sizeof(plan));
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "SumChildren") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "CheckInteger") == NULL);
    sxml_xquery_query_destroy(compiled);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("32")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_linked_scalar_helper(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view query = TEXT(
        "declare function local:mix($x as xs:integer) as xs:integer { "
        "if ($x gt 900000) then ($x idiv ($x - 1000000)) + 13 "
        "else (($x * 3 + 17) mod 1000003) - 5 }; "
        "declare function local:twice($x as xs:integer) as xs:integer { local:mix(local:mix($x)) }; "
        "(local:twice(5), try { local:twice(1000000) } catch err:FOAR0001 { 'zero' })");
    sxml_xquery_query *compiled = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor, .expression_text = query},
        &compiled) == SXML_STATUS_OK);
    char plan[2048] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1}, &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "CallScalar function#") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "idiv r") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "fused branch; false ->") != NULL);
    sxml_xquery_query_destroy(compiled);
    query_run run = {.expression_text = query};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("93 zero")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_register_scans_array_members(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view query = TEXT(
        "let $array := [[(2, 3), 2], [3, 1], []], $seen := map{3: true()}, $from := (1, 2, 3) "
        "let $next := distinct-values(for $i in $from for $child in $array($i)?* "
        "where not(map:contains($seen, $child)) return $child) "
        "return ($next, count($next))");
    sxml_xquery_query *compiled = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = query},
        &compiled) == SXML_STATUS_OK);
    char plan[1024] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "NextMember") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "AddDistinct without map membership") != NULL);
    sxml_xquery_query_destroy(compiled);
    query_run run = {.expression_text = query};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2 1 2")));

    run.expression_text = TEXT(
        "let $array := [[1, 2], [2, 1]] "
        "return distinct-values(for $i in 1 to 2 for $child in $array($i)?* "
        "where map:contains(map{2: true()}, $child) return $child)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2")));

    run.expression_text = TEXT(
        "let $row := array:subarray([4, (), (2, 3), (2 to 4)], 2), "
        "$array := array:append(array:subarray([[1], $row, [3, 1], [4]], 2, 3), []) "
        "return distinct-values(for $i in 1 to 4 return $array($i)?*)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2 3 4 1")));

    run.expression_text = TEXT(
        "let $array := [[2.0, 2, 0, -2, 0], [1]] "
        "let $out := distinct-values(for $i in 1 to 2 return $array($i)?*) "
        "return ($out[1] instance of xs:decimal, $out)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true 2 0 -2 1")));

    run.expression_text = TEXT(
        "let $array := [[1]] return distinct-values(for $i in 1 to 2 return $array($i)?*)");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAY0001")));
#define MEMBERSHIP_QUERY(seen) \
    "let $array := array { for $i in 1 to 25 return [$i, $i] }, $seen := " seen " " \
    "let $out := distinct-values(for $i in 1 to 16 for $value in $array($i)?* " \
    "where not(map:contains($seen, $value)) return $value) " \
    "return (count($out), sum($out), 2 = $out)"
    run.expression_text = TEXT(MEMBERSHIP_QUERY("map{2: true(), 5: true(), 40: true()}"));
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("14 129 false")));
    run.expression_text = TEXT(MEMBERSHIP_QUERY("map{2: true(), 5.0: true(), 40: true()}"));
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("14 129 false")));
#undef MEMBERSHIP_QUERY
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_register_appends_map_keys(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view query = TEXT(
        "let $seed := map{1.0: 'first', 3: 'third'}, $keys := (3, 1, 2, 'new', 2), $value := 'added' "
        "let $m := map:merge(($seed, for $k in $keys return map:entry($k, $value))) "
        "return (map:keys($m)[1] instance of xs:decimal, map:keys($m), $m?1, $m?new, map:size($seed))");
    sxml_xquery_query *compiled = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = query},
        &compiled) == SXML_STATUS_OK);
    char plan[1024] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "AppendMapKeys") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "may reuse private base") == NULL);
    sxml_xquery_query_destroy(compiled);
    query_run run = {.expression_text = query};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true 1 3 2 new first added 2")));

    run.expression_text = TEXT(
        "let $seed := map{1.0: 77, 3: 99}, $keys := (1 to 128) "
        "let $m := map:merge(($seed, for $k in $keys return map:entry($k, true()))) "
        "return (map:size($m), $m?1, $m?3, $m?128, map:keys($m)[1] instance of xs:decimal)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("128 77 99 true true")));

    run.expression_text = TEXT(
        "let $seed := map{'x': 7}, $keys := (<k>x</k>, 'y') "
        "let $m := map:merge(($seed, for $k in $keys return map:entry($k, 0))) "
        "return ($m?x, $m?y)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("7 0")));

    run.expression_text = TEXT(
        "declare function local:grow($seen, $i) { "
        "if ($i gt 16) then $seen else "
        "let $keys := $i to ($i + 1) "
        "let $next := map:merge(($seen, for $key in $keys return map:entry($key, true()))) "
        "return local:grow($next, $i + 2) }; "
        "let $seed := map:put(map {0: true()}, 1, true()), $out := local:grow($seed, 2) "
        "return (map:size($seed), map:size($out), map:contains($seed, 16), map:contains($out, 16))");
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = run.expression_text},
        &compiled) == SXML_STATUS_OK);
    memset(plan, 0, sizeof(plan));
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "AppendMapKeys may reuse private base") != NULL);
    sxml_xquery_query_destroy(compiled);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2 18 false true")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_tail_calls(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view query = TEXT(
        "declare function local:rotate($left, $right, $turns) { "
        "if ($turns eq 0) then $left else local:rotate($right, $left, $turns - 1) }; "
        "(local:rotate(7, 11, 9999), local:rotate(7, 11, 10000), "
        "local:rotate(false(), true(), 5))");
    sxml_xquery_query *compiled = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = query},
        &compiled) == SXML_STATUS_OK);
    char plan[1024] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "Restart") != NULL);
    sxml_xquery_query_destroy(compiled);
    query_run run = {.expression_text = query};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("11 7 true")));

    run.expression_text = TEXT(
        "declare function local:increment($left, $value) { if ($left eq 0) then $value "
        "else local:increment($left - 1, $value + 1) }; local:increment(2, 9223372036854775807)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("9223372036854775809")));
    run.expression_text = TEXT(
        "declare function local:divide($left, $value) { if ($left eq 0) then $value "
        "else local:divide($left - 1, 10 idiv $value) }; local:divide(2, 0)");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    run.expression_text = TEXT(
        "declare function local:rotate($left as xs:boolean, $right as xs:boolean, "
        "$turns as xs:integer) as xs:boolean { if ($turns eq 0) then $left "
        "else local:rotate($right, $left, $turns - 1) }; "
        "local:rotate(false(), true(), 10001)");
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = run.expression_text},
        &compiled) == SXML_STATUS_OK);
    memset(plan, 0, sizeof(plan));
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "CheckBoolean") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "Restart") != NULL);
    sxml_xquery_query_destroy(compiled);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true")));

    run.expression_text = TEXT(
        "declare function local:check($left as xs:integer, $value) as xs:boolean { "
        "if ($left eq 0) then $value else local:check($left - 1, $value) }; local:check(3, 1)");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPTY0004")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_inlines_helpers(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view query = TEXT(
        "declare function local:next($n as xs:integer) as xs:integer { $n - 1 }; "
        "declare function local:term($n) { let $multiplier := 2 return $n * $multiplier + 1 }; "
        "declare function local:add($n, $acc) { let $term := local:term($n) return $acc + $term }; "
        "declare function local:loop($n, $acc) { if ($n eq 0) then $acc "
        "else local:loop(local:next($n), local:add($n, $acc)) }; local:loop(40, 0)");
    sxml_xquery_query *compiled = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = query},
        &compiled) == SXML_STATUS_OK);
    char plan[1024] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "Inlined helper depth 2") != NULL);
    SXML_TEST_EXPECT(state, strstr(plan, "Restart") != NULL);
    sxml_xquery_query_destroy(compiled);
    query_run run = {.expression_text = query};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1680")));

    run.expression_text = TEXT(
        "declare function local:check($flag) as xs:boolean { $flag }; "
        "declare function local:loop($n, $flag) { if ($n eq 0) then $flag "
        "else local:loop($n - 1, local:check($flag)) }; local:loop(2, 1)");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPTY0004")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_register_counts_collection_projections(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view query = TEXT(
        "let $m := map{'one': (1, 2), 'two': (), 'three': 3}, $a := [(1 to 8), (), 9] "
        "return (count(map:keys($m)), count(map:entries($m)), count(map:items($m)), "
        "count(array:items($a)), exists(array:items([()])), empty(map:items(map{'x': ()})))");
    sxml_xquery_query *compiled = NULL;
    SXML_TEST_REQUIRE(state, sxml_xquery_query_create(
        fixture_allocator(&test_fixture),
        &(sxml_xquery_query_configuration){.processor = test_fixture.processor,
                                          .expression_text = query},
        &compiled) == SXML_STATUS_OK);
    char plan[2048] = {0};
    size_t size = 0;
    SXML_TEST_EXPECT(state, sxml_xquery_query_write_plan(compiled,
        (sxml_memory_view){.bytes = (uint8_t *)plan, .byte_count = sizeof(plan) - 1},
        &size) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strstr(plan, "CountCollection") != NULL);
    sxml_xquery_query_destroy(compiled);
    query_run run = {.expression_text = query};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("3 3 3 9 false true")));

    run.expression_text = TEXT(
        "let $keys := map:keys(map{1: 'first', 2: 'second'}) "
        "return (count($keys), $keys)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2 1 2")));

    run.expression_text = TEXT(
        "let $values := generate(1, fn($n) { if ($n eq 5) then error() else $n + 1 }), "
        "$m := map{'values': $values} return count(map:items($m))");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOER0000")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_indexed_declared_function_overloads(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "declare function local:pick($a, $b, $c := 30) { $a + $b + $c }; "
        "declare function local:a() { 1 }; declare function local:b() { 2 }; "
        "declare function local:c() { 3 }; declare function local:d() { 4 }; "
        "declare function local:e() { 5 }; declare function local:f() { 6 }; "
        "declare function local:pick($a) { $a * 2 }; "
        "(local:pick(7), local:pick(1, 2), local:pick(1, 2, 3), abs(-3))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("14 33 6 3")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static const sxml_test_case xquery_test_cases[] = {
    {.name = "indexed_declared_function_overloads", .function = test_indexed_declared_function_overloads},
    {.name = "register_counts_collection_projections", .function = test_register_counts_collection_projections},
    {.name = "scalar_inlines_helpers", .function = test_scalar_inlines_helpers},
    {.name = "scalar_tail_calls", .function = test_scalar_tail_calls},
    {.name = "register_appends_map_keys", .function = test_register_appends_map_keys},
    {.name = "register_scans_array_members", .function = test_register_scans_array_members},
    {.name = "linked_scalar_helper", .function = test_linked_scalar_helper},
    {.name = "scalar_recursive_function_and_fallback", .function = test_scalar_recursive_function_and_fallback},
    {.name = "register_report_and_fallback", .function = test_register_report_and_fallback},
    {.name = "register_keyed_and_scalar_plans", .function = test_register_keyed_and_scalar_plans},
    {.name = "queries_round_trip", .function = test_queries_round_trip},
    {.name = "cursor_high_position_under_heap_limit",
     .function = test_cursor_high_position_under_heap_limit},
    {.name = "output_declarations_give_serialization_parameters",
     .function = test_output_declarations_give_serialization_parameters},
    {.name = "parameter_document_is_under_declarations",
     .function = test_parameter_document_is_under_declarations},
    {.name = "output_declaration_errors_are_static",
     .function = test_output_declaration_errors_are_static},
    {.name = "external_variables_and_context_value",
     .function = test_external_variables_and_context_value},
    {.name = "library_module_is_not_a_query", .function = test_library_module_is_not_a_query},
    {.name = "query_lifecycle_checks_its_arguments",
     .function = test_query_lifecycle_checks_its_arguments},
    {.name = "compile_survives_every_allocation_failure",
     .function = test_compile_survives_every_allocation_failure},
    {.name = "xml_1_1_query_text", .function = test_xml_1_1_query_text},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){
            .name = "xquery",
            .cases = xquery_test_cases,
            .case_count = SXML_TEST_COUNT(xquery_test_cases),
        },
        (sxml_test_command_line){
            .argument_count = argument_count,
            .arguments = arguments,
        });
}
