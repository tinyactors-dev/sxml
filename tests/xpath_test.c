/*
 * Tests for include/sxml/xpath.h through the public API alone: slice
 * queries compiled, evaluated and written by the adaptive method, the
 * static context (namespaces, variables, static base URI), the dynamic
 * context (context value, bindings, available documents, the resolver,
 * the clock), nested evaluations, limits, sequence types given as text,
 * and allocation-failure loops on compile and evaluate (D23). Every case
 * checks for leaked cells and allocations.
 *
 * Golden file: tests/memory_test.c.
 */
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/processor.h"
#include "sxml/schema.h"
#include "sxml/serialize.h"
#include "sxml/types.h"
#include "sxml/xdm.h"
#include "sxml/xpath.h"
#include "test_runner.h"

#include <stdalign.h>
#include <string.h>

#define TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

/* Levels of parentheses in default_limits_allow_deep_input. */
#define TEST_NESTING_DEPTH ((size_t)2000)

/* ---------------------------------------------------------------- Fixture */

/* 2026-10-16T12:30:45.5-05:00, implicit timezone +02:00. */
static const sxml_clock_reading fixture_clock_reading = {
    .current_date_time = {.year = 2026,
                          .month = 10,
                          .day = 16,
                          .hour = 12,
                          .minute = 30,
                          .second = 45,
                          .nanosecond = 500000000,
                          .has_timezone = true,
                          .timezone_offset_minutes = -300},
    .implicit_timezone_offset_minutes = 120,
};

static const char works_text[] =
    "<works><employee name='Jane Doe 1'><hours>40</hours><hours>20</hours>"
    "</employee><employee name='John Doe 2'><hours>30</hours></employee>"
    "</works>";

static const char staff_text[] = "<staff><employee><hours>10</hours></employee></staff>";

static const sxml_resource_entry fixture_resources[] = {
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/works.xml"),
     .content = {.bytes = (const uint8_t *)works_text, .byte_count = sizeof(works_text) - 1}},
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/staff.xml"),
     .content = {.bytes = (const uint8_t *)staff_text, .byte_count = sizeof(staff_text) - 1}},
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/broken.xml"),
     .content = SXML_BYTE_VIEW_INITIALIZER("<a><b></a>")},
    /* Text resources (packet 2.12): lines ending in CR LF, CR and LF. */
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/lines.txt"),
     .content = SXML_BYTE_VIEW_INITIALIZER("one\r\ntwo\rthree\n")},
    /* "hi" in UTF-16LE with a byte order mark. */
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/utf16.txt"),
     .content = {.bytes = (const uint8_t *)"\xFF\xFEh\0i\0", .byte_count = 6}},
    /* Not UTF-8: a lone continuation byte. */
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/latin1.txt"),
     .content = SXML_BYTE_VIEW_INITIALIZER("caf\xE9")},
    /* U+0001 is not an XML character. */
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/control.txt"),
     .content = SXML_BYTE_VIEW_INITIALIZER("a\x01")},
    {.uri = SXML_BYTE_VIEW_INITIALIZER("http://example.com/docs/data.json"),
     .content = SXML_BYTE_VIEW_INITIALIZER("{\"a\": [1, 2]}")},
};

static const sxml_resource_entry_view fixture_resource_view = {
    .resource_entries = fixture_resources,
    .resource_entry_count = sizeof(fixture_resources) / sizeof(fixture_resources[0])};

typedef struct fixture {
    sxml_counting_allocator *counting_allocator;
    sxml_processor *processor;
    sxml_output_buffer *output_buffer;
} fixture;

typedef struct fixture_options {
    uint64_t failing_allocation_number;
    sxml_processor_limits limits;
    sxml_optional_feature_view optional_features;
} fixture_options;

static sxml_allocator fixture_allocator(const fixture *test_fixture) {
    return sxml_counting_allocator_as_allocator(test_fixture->counting_allocator);
}

static sxml_status fixture_create(const fixture_options *options, fixture *test_fixture) {
    *test_fixture = (fixture){.counting_allocator = NULL, .processor = NULL, .output_buffer = NULL};
    sxml_status status = sxml_counting_allocator_create(
        sxml_default_allocator(),
        &(sxml_counting_allocator_configuration){.backing_allocator = sxml_default_allocator(),
                                                 .failing_allocation_number =
                                                     options->failing_allocation_number},
        &test_fixture->counting_allocator);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_allocator allocator = fixture_allocator(test_fixture);
    status = sxml_processor_create(
        allocator,
        &(sxml_processor_configuration){
            .allocator = allocator,
            .limits = options->limits,
            .resource_resolver = sxml_table_resource_resolver(&fixture_resource_view),
            .clock = sxml_fixed_clock(&fixture_clock_reading),
            .optional_features = options->optional_features},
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

/* An inline atomic item (no cell): an integer or a boolean. */
static sxml_item make_inline_item(const fixture *test_fixture, sxml_atomic_item_request request) {
    sxml_item item = {.representation = 0};
    if (sxml_atomic_item_make(sxml_processor_get_item_heap(test_fixture->processor), &request,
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
    /* Out: the error record of the failure. */
    sxml_error_record error_record;
} query_run;

/* Compiles and evaluates run->expression_text; writes the value, owned, to
   *result. The expression is destroyed before returning. */
static sxml_status evaluate_query(const fixture *test_fixture, query_run *run,
                                  sxml_sequence *result) {
    memset(&run->error_record, 0, sizeof(run->error_record));
    sxml_xpath_expression *expression = NULL;
    sxml_status status = sxml_xpath_expression_create(
        fixture_allocator(test_fixture),
        &(sxml_xpath_expression_configuration){.processor = test_fixture->processor,
                                               .expression_text = run->expression_text,
                                               .source_name = TEXT("test.xpath"),
                                               .static_context = run->static_context,
                                               .error_record = &run->error_record},
        &expression);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = sxml_xpath_expression_evaluate(
        expression,
        &(sxml_xpath_evaluation_request){.dynamic_context = run->dynamic_context,
                                         .error_record = &run->error_record},
        result);
    sxml_xpath_expression_destroy(expression);
    return status;
}

/* Compiles and evaluates run->expression_text and writes the result by the
   adaptive method into the fixture's output buffer (cleared first). */
static sxml_status run_query(const fixture *test_fixture, query_run *run) {
    sxml_output_buffer_clear(test_fixture->output_buffer);
    sxml_sequence result = sxml_sequence_empty();
    sxml_status status = evaluate_query(test_fixture, run, &result);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = sxml_serialize_sequence(
        sxml_processor_get_item_heap(test_fixture->processor),
        &(sxml_serialization_request){
            .value = result,
            .serialization_parameters = {.serialization_method =
                                             SXML_SERIALIZATION_METHOD_ADAPTIVE,
                                         .has_item_separator = true,
                                         .item_separator = TEXT(" ")},
            .error_record = &run->error_record},
        sxml_output_buffer_as_output_stream(test_fixture->output_buffer));
    sxml_sequence_release(result);
    return status;
}

static bool output_is(const fixture *test_fixture, sxml_byte_view expected) {
    return sxml_byte_view_equals(sxml_output_buffer_get_bytes(test_fixture->output_buffer),
                                 expected);
}

static bool error_code_is(const query_run *run, sxml_byte_view local_name) {
    return sxml_byte_view_equals(run->error_record.code.local_name, local_name);
}

/* ----------------------------------------------------------- Slice cases */

/* A slice query (tests/qt4/torture-slice.txt) and its adaptive output, or
   the error code it raises. */
typedef struct slice_case {
    const char *test_case_name;
    sxml_byte_view expression_text;
    sxml_byte_view expected_output;
    sxml_byte_view expected_error_code;
} slice_case;

#define SLICE_VALUE(name, text, output)                                                   \
    {.test_case_name = (name),                                                           \
     .expression_text = SXML_BYTE_VIEW_INITIALIZER(text),                                \
     .expected_output = SXML_BYTE_VIEW_INITIALIZER(output),                              \
     .expected_error_code = {.bytes = NULL, .byte_count = 0}}

#define SLICE_ERROR(name, text, code)                                                     \
    {.test_case_name = (name),                                                           \
     .expression_text = SXML_BYTE_VIEW_INITIALIZER(text),                                \
     .expected_output = {.bytes = NULL, .byte_count = 0},                                \
     .expected_error_code = SXML_BYTE_VIEW_INITIALIZER(code)}

static const slice_case slice_cases[] = {
    SLICE_VALUE("K-NumericAdd-29", "1+1 eq 2", "true()"),
    SLICE_VALUE("op-numeric-addint2args-1", "xs:int(\"-1873914410\") + xs:int(\"-273569238\")",
                "-2147483648"),
    SLICE_VALUE("op-numeric-divideint2args-1",
                "xs:int(\"-2147483648\") div xs:int(\"-2147483648\")", "1"),
    SLICE_VALUE("K2-NumericMod-9", "xs:float(\"NaN\") mod 3", "xs:float(\"NaN\")"),
    SLICE_ERROR("K-ValCompTypeChecking-1", "(1, 2, 3) eq 3", "XPTY0004"),
    SLICE_VALUE("fn-substring-25", "substring(\"\xF0\x90\x80\x81\", 1, 2)",
                "\"\xF0\x90\x80\x81\""),
    SLICE_VALUE("fn-tokenize-1a", "fn:tokenize(\"abba\", \".?\")", "\"\" \"\" \"\" \"\" \"\""),
    SLICE_VALUE("filterexpressionhc2", "((1 to 25)[. mod 2 eq 0])",
                "2 4 6 8 10 12 14 16 18 20 22 24"),
    SLICE_VALUE("bang-1", "(1 to 10)!(.*.)", "1 4 9 16 25 36 49 64 81 100"),
    SLICE_ERROR("K-QuantExprWithout-79", "some $foo in $foo satisfies 1", "XPST0008"),
    SLICE_VALUE("RangeExpr-408a", "count(100000000000 to 100000000003)", "4"),
    SLICE_VALUE("casthc31", "xs:dateTime(\"1999-05-31T13:20:00-05:00\") cast as xs:date",
                "xs:date(\"1999-05-31-05:00\")"),
    SLICE_VALUE("integer-attribute-cast",
                "let $e := parse-xml('<e a=\" +0042 \" b=\"-184467440737095516161\"/>')/e "
                "return (xs:integer($e/@a), $e/@b cast as xs:integer, xs:integer($e/@missing))",
                "42 -184467440737095516161"),
    SLICE_ERROR("integer-attribute-cast-invalid",
                "parse-xml('<e a=\"1.5\"/>')/e/@a cast as xs:integer", "FORG0001"),
    SLICE_ERROR("integer-attribute-cast-cardinality",
                "xs:integer(parse-xml('<e a=\"1\" b=\"2\"/>')/e/@*)", "XPTY0004"),
    SLICE_VALUE("integer-element-cast",
                "let $e := parse-xml('<root><flat> +0042 </flat><nested>1<n>2</n>3</nested>"
                "<wide>184467440737095516161</wide></root>')/root "
                "return ($e/flat cast as xs:integer, xs:integer($e/nested), xs:integer($e/wide))",
                "42 123 184467440737095516161"),
    SLICE_ERROR("treat-as-1",
                "let $var := (100+200) div 2 return fn:concat($var treat as xs:string,\"a "
                "string\")",
                "XPDY0050"),
    SLICE_VALUE("inline-fn-004",
                "sum(for $i in 1 to 6 return let $add := function($x){$x + $i} return $add(4))",
                "45"),
    SLICE_ERROR("inline-fn-005", "(1 to 4) ! (let $add := function($x){$x + .} return $add(4))",
                "XPDY0002"),
    SLICE_VALUE("DynamicFunctionCall-143",
                "let $f := (abs#1, round#1, floor#1, ceiling#1) return $f(23.7)",
                "23.7 24 23 24"),
    SLICE_VALUE("ArrowPostfix-108", "let $usd := \"$\" => concat(?) return $usd(3)", "\"$3\""),
    SLICE_VALUE("for-each-402", "for-each(22 to 28, fn($it, $pos){$pos, $it})",
                "1 22 2 23 3 24 4 25 5 26 6 27 7 28"),
    SLICE_ERROR("fn-filter-003", "fn:filter( fn:boolean#1 )", "XPST0017"),
    SLICE_VALUE("fold-right-013", "fold-right(1 to 1000000, 0, function($a, $b){ $b + 1 })",
                "1000000"),
    SLICE_VALUE("fn-sort-22",
                "fn:sort( (map{\"key\":1, \"value\":89}, map{\"key\":6, \"value\":21}, "
                "map{\"key\":2, \"value\":33}), (), map:get(?, \"key\"))?value",
                "89 33 21"),
    SLICE_VALUE("map-merge-401",
                "map:merge(({17:0}, {29:0}, {'a':0}, {-234:0}, {86:0}, {445:0}, {101:0}, "
                "{'e':0})) => map:keys()",
                "17 29 \"a\" -234 86 445 101 \"e\""),
    SLICE_VALUE("UnaryLookup-023", "[['a', 'b', 'c'], ['b', 'c', 'd'], ['e', 'f', 'b']]!?*!?1",
                "\"a\" \"b\" \"e\""),
    SLICE_ERROR("array-subarray-312", "array:subarray([1,2,3], 2, 3)", "FOAY0001"),
    SLICE_VALUE("fn-parse-json-050",
                "parse-json('{\"a\":1, \"b\":2, \"a\":3}', map{'duplicates':'use-first'})",
                "{\"a\":1.0e0,\"b\":2.0e0}"),
    SLICE_VALUE("xml-to-json-015",
                "xml-to-json(json-to-xml('{\"A\":1, \"B\":2, \"C\":3, \"D\":4, \"E\":5}'))",
                "\"{\"\"A\"\":1,\"\"B\"\":2,\"\"C\"\":3,\"\"D\"\":4,\"\"E\"\":5}\""),
    SLICE_VALUE("parse-xml-012", "parse-xml(\"<a>foo</a>\") is parse-xml(\"<a>foo</a>\")",
                "false()"),
    SLICE_VALUE("fn-root-29", "let $j := jtree([1,2,3]) return $j is root($j/*[3])", "true()"),
    SLICE_VALUE("deep-equal-40-comments-001",
                "deep-equal(parse-xml('<a><!--foo--></a>'), parse-xml('<a><!--bar--></a>'))",
                "true()"),
    SLICE_ERROR("fn-error-1", "fn:error()", "FOER0000"),
};

/* The functions packet 1.23b added (D91), through the public API, with
   examples from F&O 4.0. */
static const slice_case library_cases[] = {
    SLICE_VALUE("math", "math:pi(), math:pow(2, 10), math:pow(-2, 3), math:pow(0, 0), "
                        "math:sqrt(-0e0), math:log(0), math:atan2(1, 0) * 2 eq math:pi(), "
                        "math:exp10(2), math:pow((), 2)",
                "3.141592653589793e0 1.024e3 -8.0e0 1.0e0 -0.0e0 -INF true() "
                "1.0e2"),
    SLICE_VALUE("math-pow-parity", "math:pow(-1, 9007199254740993)", "-1.0e0"),
    SLICE_VALUE("qname-parts",
                "let $q := QName('http://a', 'p:l') return (local-name-from-QName($q), "
                "prefix-from-QName($q), namespace-uri-from-QName($q), expanded-QName($q), "
                "prefix-from-QName(QName('', 'l')), expanded-QName(QName('', 'l')))",
                "\"l\" \"p\" \"http://a\" \"Q{http://a}l\" \"Q{}l\""),
    SLICE_VALUE("in-scope-namespaces",
                "let $e := parse-xml('<z:a xmlns=\"http://one\" xmlns:z=\"http://two\"><b "
                "xmlns=\"\"/></z:a>')/* return (sort(in-scope-prefixes($e)), "
                "in-scope-namespaces($e)?z, namespace-uri-for-prefix('z', $e), "
                "namespace-uri-for-prefix((), $e), count(namespace-uri-for-prefix('', $e/b)))",
                "\"\" \"xml\" \"z\" \"http://two\" \"http://two\" \"http://one\" 0"),
    SLICE_VALUE("node-properties",
                "let $d := parse-xml('<a xml:base=\"http://b/c/\"><e/></a>') return "
                "(base-uri($d//e), has-children($d/a), has-children($d//e), "
                "count(document-uri($d)))",
                "\"http://b/c/\" true() false() 0"),
    SLICE_VALUE("strings",
                "translate('--aaa--', 'abc-', 'ABC'), substring-before-last('a.b.c', '.'), "
                "substring-after-last('a.b.c', '.'), codepoint-equal('a', 'a'), "
                "contains-token('red green blue ', ' green'), contains-token('a', ' ')",
                "\"AAA\" \"a.b\" \"c\" true() true() false()"),
    SLICE_VALUE("uri-escaping",
                "encode-for-uri('a b/~'), iri-to-uri('http://a/b c{}'), "
                "escape-html-uri('a b<é')",
                "\"a%20b%2F~\" \"http://a/b%20c%7B%7D\" \"a b<%C3%A9\""),
    SLICE_VALUE("slice", "slice(1 to 5, 2, 4), slice(1 to 5, -2), slice(1 to 5, step := -2)",
                "2 3 4 4 5 5 3 1"),
    /* slice-195: bounds at the limits of xs:long keep their parity. */
    SLICE_VALUE("slice-limits",
                "slice(('a', 'b', 'c'), 9223372036854775807, -9223372036854775807 - 1, -2), "
                "slice(1 to 3, -9223372036854775807 - 1, (), 9223372036854775807)",
                "\"c\" \"a\" 3"),
    SLICE_VALUE("sequences",
                "items-at(('a', 'b', 'c'), (3, 1, 7)), replicate((1, 2), 2), "
                "insert-separator(1 to 3, 0), foot(1 to 4), trunk(1 to 3), void(1 to 9), "
                "identity(7), unordered(8)",
                "\"c\" \"a\" 1 2 1 2 1 0 2 0 3 4 1 2 7 8"),
    SLICE_VALUE("comparisons",
                "compare('a', 'b'), compare(2, 1.0), compare(xs:double('NaN'), 1), "
                "atomic-equal(1, 1.0), all-equal((1, 1.0, 1e0)), all-different((1, 2, 1)), "
                "default-collation()",
                "-1 1 -1 true() true() false() "
                "\"http://www.w3.org/2005/xpath-functions/collation/codepoint\""),
    SLICE_ERROR("compare-families", "compare(1, 'a')", "XPTY0004"),
    SLICE_VALUE("more",
                "duplicate-values((1, 2, 1, 1.0, 3, 2)), "
                "dateTime(xs:date('1999-12-31Z'), xs:time('24:00:00')), "
                "trim-space('  a b  '), trim-space('  a ', {'side': 'start'}), "
                "parse-integer(' -1_000 '), parse-integer('FFFF FFFF', 16), "
                "parse-integer('zzzzzzzzzzzzzzzzzzzz', 36), "
                "let $d := parse-xml('<a><b/></a>') return "
                "(generate-id($d//b) = generate-id($d/a/b), generate-id($d//b) = generate-id($d/a))",
                "1 2 xs:dateTime(\"1999-12-31T00:00:00Z\") \"a b\" \"a \" -1000 4294967295 "
                "13367494538843734067838845976575 true() false()"),
    /* Packet 2.27: element() selects no JNode, * every one (XPath 4.0,
       4.7.5.4 and 4.7.5.5). */
    SLICE_VALUE("sweep-2.27",
                "let $j := jtree({'a': {'b': 1}}) return "
                "(count($j/a/self::element()), count($j/a/self::*), count($j/element()), "
                "count($j/*)), "
                "build-dateTime({'year': parse-xml('<y>2026</y>')/y, 'month': 3, 'day': 26})",
                "0 1 0 1 xs:date(\"2026-03-26\")"),
    /* Packet 2.19: JNode ids (F&O 4.0, 14.1.11), decimal and double zero,
       a computed constructor in XPath 4.0 (section 4.13). */
    SLICE_VALUE("sweep-2.19",
                "let $j := jtree({'a': 1, 'b': [1, 2]}) return "
                "(generate-id($j/a) = generate-id($j/a), generate-id($j/a) = generate-id($j/b), "
                "matches(generate-id($j/b/*[2]), '^[A-Za-z][A-Za-z0-9]*$')), "
                "0.0 eq 0e0, count(distinct-values((0.0, -0e0))), string(element #e {'t'}), "
                "element #e {} instance of element(e, xs:untyped), "
                "count(reverse(1 to 100000000000)), 1 = reverse(1 to 100000000000), "
                "reverse(reverse(1 to 3)), reverse(1 to 3)[2], "
                "parse-json('\"a\\u0000\"', {'fallback': fn($s) { 'F' }}), "
                "deep-equal(fn($x) { fn($y) { $x + $y } }, fn($a) { fn($b) { $a + $b } }), "
                "deep-equal(fn($x) { $x }, fn($x) { $x + 1 }), "
                "deep-equal(concat('a', ?), concat('a', ?)), "
                "deep-equal(fn($x) { fn($y) { $x + $y } }(1), fn($x) { fn($y) { $x + $y } }(2))",
                "true() false() true() true() 1 \"t\" true() 100000000000 true() 1 2 3 2 \"aF\" "
                "true() false() true() false()"),
    SLICE_ERROR("dateTime-timezones",
                "dateTime(xs:date('1999-12-31Z'), xs:time('12:00:00+01:00'))", "FORG0008"),
    SLICE_ERROR("parse-integer-radix", "parse-integer('12', 37)", "FORG0011"),
    SLICE_ERROR("parse-integer-digits", "parse-integer('19', 8)", "FORG0012"),
    SLICE_VALUE("durations",
                "years-from-duration(xs:yearMonthDuration('P20Y15M')), "
                "months-from-duration(xs:yearMonthDuration('-P20Y18M')), "
                "days-from-duration(xs:dayTimeDuration('P3DT55H')), "
                "hours-from-duration(xs:dayTimeDuration('-P3DT10H')), "
                "minutes-from-duration(xs:dayTimeDuration('-P5DT12H30M')), "
                "seconds-from-duration(xs:dayTimeDuration('P3DT10H12.5S')), "
                "seconds-from-duration(xs:dayTimeDuration('-PT256S'))",
                "21 -6 5 -10 -30 12.5 -16"),
};

static void test_library_functions_of_packet_1_23b(sxml_test_state *state) {
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(library_cases); case_index += 1) {
        const slice_case *test = &library_cases[case_index];
        fixture test_fixture;
        SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                                &test_fixture) == SXML_STATUS_OK);
        query_run run = {.expression_text = test->expression_text};
        const sxml_status status = run_query(&test_fixture, &run);
        if (test->expected_error_code.byte_count > 0) {
            SXML_TEST_EXPECT(state, sxml_status_has_error_record(status));
            SXML_TEST_EXPECT(state, error_code_is(&run, test->expected_error_code));
        } else {
            SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
            SXML_TEST_EXPECT(state, output_is(&test_fixture, test->expected_output));
        }
        SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
    }
}

static void test_slice_queries_round_trip(sxml_test_state *state) {
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(slice_cases); case_index += 1) {
        const slice_case *test = &slice_cases[case_index];
        fixture test_fixture;
        SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                                &test_fixture) == SXML_STATUS_OK);
        query_run run = {.expression_text = test->expression_text};
        const sxml_status status = run_query(&test_fixture, &run);
        if (test->expected_error_code.byte_count > 0) {
            SXML_TEST_EXPECT(state, sxml_status_has_error_record(status));
            SXML_TEST_EXPECT(state, error_code_is(&run, test->expected_error_code));
        } else {
            SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
            SXML_TEST_EXPECT(state, output_is(&test_fixture, test->expected_output));
        }
        SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
    }
}

static void test_positional_filters_read_the_known_size(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "(1 to 1000000)[last()], (1 to 4)[position() eq last()], "
        "(9, 8, 7)[last() gt position()], empty(()[last()]), 'one'[last()], "
        "name(parse-xml('<p><a/><b/><c/></p>')/p/c/preceding-sibling::*[last()])")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1000000 4 9 8 true() \"one\" \"a\"")));
    run.expression_text = TEXT(
        "let $r := parse-xml('<r z=\"1\" a=\"2\"><n v=\"1\"/><n v=\"3\"><n v=\"4\"/></n><!--end--></r>')/r "
        "return (string($r/child::n[last()]/@v), string($r/descendant::n[last()]/@v), "
        "string($r/@z[last()]), string($r/n[1]/descendant-or-self::n[last()]/@v), "
        "empty($r/child::missing[last()]))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("\"3\" \"4\" \"1\" \"1\" true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_aggregates_read_integer_range_bounds(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $full := -9223372036854775808 to 9223372036854775807 "
        "return (sum(-4 to 7), sum(reverse(-4 to 7)), sum(1 to 5), "
        "avg(1 to 4), avg(reverse(-4 to -1)), min(reverse(-4 to 7)), max(-4 to 7), "
        "sum(9223372036854775806 to 9223372036854775807), "
        "sum($full), avg($full), min(reverse($full)), max($full), "
        "sum(4 to 2, 'empty'), avg(2 to 2) instance of xs:decimal)")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("18 18 15 2.5 -2.5 -4 7 18446744073709551613 -9223372036854775808 -0.5 "
             "-9223372036854775808 9223372036854775807 \"empty\" true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_integer_reduction_keeps_fallback_semantics(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "sum(parse-xml('<r><n v=\" +23 \"/><n v=\"-7\"/><n/></r>')/r/n/@v ! xs:integer(.))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("16")));
    run.expression_text = TEXT("sum(for $i in 1 to 3 return $i * 9223372036854775807)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("55340232221128654842")));
    run.expression_text = TEXT("sum(for $i in -1 to 1 return 3 idiv $i)");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    run.expression_text = TEXT("sum(parse-xml('<r><n v=\"12x\"/></r>')/r/n/@v ! (. cast as xs:integer))");
    SXML_TEST_EXPECT(state, sxml_status_has_error_record(run_query(&test_fixture, &run)));
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FORG0001")));
    run.expression_text = TEXT(
        "let $f := function($n) { let $total := sum(for $i in 1 to $n return $i * 3) "
        "return $total + $n } return ($f(4), $f(5))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("34 50")));
    run.expression_text = TEXT(
        "let $values := for $i in 1 to 5 return $i * 3, $total := sum($values) "
        "return ($total, $values)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("45 3 6 9 12 15")));
    run.expression_text = TEXT(
        "(sum(for $i in -3 to 6 return 9 - $i), "
        "sum(for $i in reverse(-4 to 4) return -7 * $i), "
        "sum(for $i in 1 to 4 return $i * $i))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("75 0 30")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* ----------------------------------------------------- Static context */

static void test_static_context_binds_namespaces_and_variables(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    sxml_name_pool *name_pool = sxml_processor_get_name_pool(test_fixture.processor);
    sxml_namespace_binding binding = {.namespace_prefix = {.index = 0},
                                      .namespace_uri = {.index = 0}};
    SXML_TEST_EXPECT(state, sxml_name_pool_intern_namespace_prefix(name_pool, TEXT("p"),
                                                                   &binding.namespace_prefix) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_name_pool_intern_namespace_uri(name_pool, TEXT("urn:p"),
                                                                &binding.namespace_uri) ==
                                SXML_STATUS_OK);
    const sxml_variable_declaration declarations[] = {
        {.variable_name = fixture_name(&test_fixture, TEXT("x")),
         .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                           .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}},
        {.variable_name = fixture_name(&test_fixture, TEXT("unbound")),
         .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                           .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}},
    };
    const sxml_static_context_configuration static_context = {
        .namespace_bindings = {.namespace_bindings = &binding, .namespace_binding_count = 1},
        .static_base_uri = {.bytes = NULL, .byte_count = 0},
        .variable_declarations = {.variable_declarations = declarations,
                                  .variable_declaration_count = 2}};
    const sxml_variable_binding bindings[] = {
        {.variable_name = declarations[0].variable_name,
         .value = sxml_sequence_from_item(make_inline_item(
             &test_fixture,
             (sxml_atomic_item_request){
                 .type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                 .datum = {.datum_kind = SXML_DATUM_KIND_INTEGER,
                           .datum_details = {.integer = 41}}}))},
    };
    const sxml_dynamic_context_configuration dynamic_context = {
        .variable_bindings = {.variable_bindings = bindings, .variable_binding_count = 1}};
    query_run run = {.expression_text = TEXT("($x + 1, xs:QName('p:a'))"),
                     .static_context = static_context,
                     .dynamic_context = dynamic_context};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("42 #Q{urn:p}a")));
    /* A declared variable without a binding raises XPDY0002. */
    run.expression_text = TEXT("$unbound");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPDY0002")));
    /* A bound value is coerced to the declared type (XPTY0004). */
    const sxml_variable_binding wrong_bindings[] = {
        {.variable_name = declarations[0].variable_name,
         .value = sxml_sequence_from_item(make_inline_item(
             &test_fixture,
             (sxml_atomic_item_request){
                 .type = sxml_builtin_type_identifier(SXML_TYPE_XS_BOOLEAN),
                 .datum = {.datum_kind = SXML_DATUM_KIND_BOOLEAN,
                           .datum_details = {.boolean = true}}}))},
    };
    run.expression_text = TEXT("$x");
    run.dynamic_context.variable_bindings =
        (sxml_variable_binding_view){.variable_bindings = wrong_bindings,
                                     .variable_binding_count = 1};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_TYPE_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPTY0004")));
    /* An undeclared variable is a static error with a location. */
    run.expression_text = TEXT("1 + $y");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_STATIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPST0008")));
    SXML_TEST_EXPECT(state, run.error_record.diagnostic.location.column_number == 5);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_static_base_uri_reaches_functions(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT("static-base-uri(), resolve-uri('../b/c.xml'), "
                                "resolve-uri('d', 'http://x.org/a/'), "
                                "count(doc('works.xml')//employee)"),
        .static_context = {.static_base_uri = TEXT("http://example.com/docs/index.xml")}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state,
                     output_is(&test_fixture,
                               TEXT("\"http://example.com/docs/index.xml\" "
                                    "\"http://example.com/b/c.xml\" \"http://x.org/a/d\" 2")));
    /* Without a static base URI, a relative URI cannot be resolved. */
    run.static_context.static_base_uri = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    run.expression_text = TEXT("resolve-uri('a')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FONS0005")));
    run.expression_text = TEXT("static-base-uri()");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("")));
    /* A static base URI must be absolute. */
    run.static_context.static_base_uri = TEXT("relative/");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* The static base URI is lexical (XPath 4.0, section 2.2.1; D91): a
   function item keeps that of its definition when another expression with
   another static base URI calls it after its own evaluation ended. */
static void test_static_base_uri_is_lexical(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    query_run definition = {
        .expression_text = TEXT("function() { static-base-uri(), count(doc('works.xml')//employee) }"),
        .static_context = {.static_base_uri = TEXT("http://example.com/docs/")}};
    sxml_sequence function_item = sxml_sequence_empty();
    SXML_TEST_REQUIRE(state, evaluate_query(&test_fixture, &definition, &function_item) ==
                                 SXML_STATUS_OK);
    const sxml_variable_declaration declaration = {
        .variable_name = fixture_name(&test_fixture, TEXT("f")),
        .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                          .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}};
    const sxml_variable_binding binding = {.variable_name = declaration.variable_name,
                                           .value = function_item};
    query_run caller = {
        .expression_text = TEXT("$f(), static-base-uri()"),
        .static_context = {.static_base_uri = TEXT("http://other.org/"),
                           .variable_declarations = {.variable_declarations = &declaration,
                                                     .variable_declaration_count = 1}},
        .dynamic_context = {.variable_bindings = {.variable_bindings = &binding,
                                                  .variable_binding_count = 1}}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &caller) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("\"http://example.com/docs/\" 2 "
                                                          "\"http://other.org/\"")));
    sxml_sequence_release(function_item);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* ----------------------------------------------------- Dynamic context */

static void test_context_value_is_a_parsed_document(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    sxml_item document = {.representation = 0};
    SXML_TEST_REQUIRE(state,
                      sxml_processor_parse_document(
                          test_fixture.processor,
                          &(sxml_xml_parse_request){
                              .input = {.bytes = (const uint8_t *)works_text,
                                        .byte_count = sizeof(works_text) - 1},
                              .source_name = TEXT("works.xml")},
                          &document) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT("sum(//hours), /works/employee[2]/@name/string()"),
                     .dynamic_context = {.has_context_value = true,
                                         .context_value = sxml_sequence_from_item(document)}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("9.0e1 \"John Doe 2\"")));
    run.expression_text = TEXT("string-join(/works/employee/@name, '|'), "
                               "count((/works, /works)/employee/@name), "
                               "empty(/works/Q{urn:other}employee/@name)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("\"Jane Doe 1|John Doe 2\" 2 true()")));
    /* The same evaluation without a focus. */
    run.dynamic_context.has_context_value = false;
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("XPDY0002")));
    sxml_item_release(document);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_reusable_attribute_index(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view input = TEXT(
        "<catalog><list><item id='hit' n='1'/><item id='miss'/><other id='hit'/>"
        "<item id='hit' n='2'/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/>"
        "<gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/>"
        "<gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/>"
        "<gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/>"
        "<gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/>"
        "<gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/><gap/>"
        "</list><list><item id='hit' n='3'/></list></catalog>");
    sxml_item document;
    SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
        test_fixture.processor, &(sxml_xml_parse_request){.input = input}, &document) ==
        SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT("string-join(/catalog/list[1]/item[@id = 'hit']/@n, '|'), "
                                "empty(/catalog/list[1]/item[@id = 'missing']), "
                                "count(/catalog/list[1]/item[@id = 'hit' and @n = '2']), "
                                "string(/catalog/list[2]/item[@id = 'hit']/@n), "
                                "string(/catalog/list[1]/item[@n = '2']/@id)"),
        .dynamic_context = {.has_context_value = true,
                            .context_value = sxml_sequence_from_item(document)}};
    for (unsigned repeat = 0; repeat < 3; repeat += 1) {
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("\"1|2\" true() 1 \"3\" \"hit\"")));
    }
    run.static_context.default_collation_uri =
        TEXT("http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive");
    run.expression_text = TEXT("count(/catalog/list[1]/item[@id = 'HIT'])");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2")));
    sxml_item_release(document);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_forward_path_cache_keeps_tree_and_node_identity(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    const sxml_byte_view input = TEXT(
        "<root><list><entry tag='one'/><entry tag='two'/><different other='three'/>"
        "<pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/>"
        "<pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/>"
        "<pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/>"
        "<pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/>"
        "<pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><pad/><!--tail--></list></root>");
    sxml_item first;
    sxml_item second;
    const sxml_xml_parse_request parse = {.input = input};
    SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
        test_fixture.processor, &parse, &first) == SXML_STATUS_OK);
    SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
        test_fixture.processor, &parse, &second) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT("let $nodes := /root/list/entry/@tag, $all := /root/list/*/@* "
                                "return (string-join($nodes, '|'), count(/root/list/missing), "
                                "$nodes[2] is /root/list/entry[2]/@tag, "
                                "$nodes instance of attribute(tag)+, "
                                "$nodes instance of attribute(other)+, "
                                "$nodes instance of element(tag)+, string-join($all, '|'), "
                                "$all[2] is $nodes[2], $all instance of attribute(tag)+, "
                                "name(/root/list/*[last()]), name(/root/descendant::*[last()]), "
                                "name(/root/list/different/@*[last()]))"),
        .dynamic_context = {.has_context_value = true}};
    for (unsigned repeat = 0; repeat < 5; repeat += 1) {
        run.dynamic_context.context_value = sxml_sequence_from_item(repeat == 3 ? second : first);
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&test_fixture,
            TEXT("\"one|two\" 0 true() true() false() false() \"one|two|three\" true() false() \"pad\" \"pad\" \"other\"")));
    }
    sxml_item_release(first);
    sxml_item_release(second);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_indexed_descendant_ranges(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    uint8_t input[4096];
    const sxml_byte_view start = TEXT("<root xmlns:p='urn:test'><p:entry id='first'>"
                                      "<p:entry id='nested'><p:entry id='inner'/></p:entry>"
                                      "<p:entry id='peer'/><entry id='other'/>");
    const sxml_byte_view padding = TEXT("<pad/><!--gap-->");
    const sxml_byte_view end = TEXT("</p:entry><p:entry id='last'/></root>");
    size_t size = start.byte_count;
    memcpy(input, start.bytes, size);
    for (unsigned index = 0; index < 130; index += 1) {
        memcpy(input + size, padding.bytes, padding.byte_count);
        size += padding.byte_count;
    }
    memcpy(input + size, end.bytes, end.byte_count);
    size += end.byte_count;
    sxml_item document;
    SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
        test_fixture.processor, &(sxml_xml_parse_request){.input = {.bytes = input, .byte_count = size}},
        &document) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $all := /descendant::Q{urn:test}entry, $first := /root/Q{urn:test}entry[1] "
            "return (count($all), count(/descendant::entry), count(/descendant::missing), "
            "string-join($all/@id, '|'), "
            "string-join($first/descendant-or-self::Q{urn:test}entry/@id, '|'), "
            "string-join($first/descendant::Q{urn:test}entry/@id, '|'), "
            "string-join($all/Q{urn:test}entry/@id, '|'), "
            "string-join($all/descendant-or-self::Q{urn:test}entry/@id, '|'), "
            "string-join($all/descendant::Q{urn:test}entry/@id, '|'), "
            "string-join($all/descendant::Q{urn:test}entry[1]/@id, '|'), "
            "$all[5] is /root/Q{urn:test}entry[2], "
            "$all instance of element(Q{urn:test}entry)+, "
            "$all instance of element(entry)*, "
            "$all instance of element(Q{urn:test}*)+, "
            "$all instance of element()?, count($all treat as element(Q{urn:test}entry)*))"),
        .dynamic_context = {.has_context_value = true,
                            .context_value = sxml_sequence_from_item(document)}};
    for (unsigned repeat = 0; repeat < 5; repeat += 1) {
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&test_fixture,
            TEXT("5 1 0 \"first|nested|inner|peer|last\" \"first|nested|inner|peer\" "
                 "\"nested|inner|peer\" \"nested|inner|peer\" "
                 "\"first|nested|inner|peer|last\" \"nested|inner|peer\" \"nested|inner\" "
                 "true() true() false() true() false() 5")));
    }
    sxml_item_release(document);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_doc_is_stable_and_resolves_through_the_resolver(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    /* fn-doc-6: two URIs, two documents; one URI, one node. */
    query_run run = {
        .expression_text = TEXT("doc('http://example.com/docs/works.xml') is "
                                "doc('http://example.com/docs/staff.xml'), "
                                "doc('works.xml') is doc('http://example.com/docs/works.xml'), "
                                "doc-available('missing.xml')"),
        .static_context = {.static_base_uri = TEXT("http://example.com/docs/")}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("false() true() false()")));
    /* fn:doc-available loads what it finds, so fn:doc gives the same node. */
    run.expression_text = TEXT("doc-available('staff.xml'), "
                               "doc('staff.xml') is doc('http://example.com/docs/staff.xml'), "
                               "doc-available('broken.xml'), doc-available(())");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() true() false() false()")));
    run.expression_text = TEXT("doc('missing.xml')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0002")));
    run.expression_text = TEXT("doc('broken.xml')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0002")));
    run.expression_text = TEXT("parse-xml('<a>')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0006")));
    /* F&O 4.0, fn:parse-xml: dtd-validation needs the dtd-validation
       feature (FODC0013 without it, D211); with it, FODC0007 for an
       invalid document, one without a DTD too (D199). */
    run.expression_text = TEXT("parse-xml('<!DOCTYPE a [<!ELEMENT a EMPTY>]><a/>', "
                               "{'dtd-validation': true()})");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0013")));
    /* F&O 4.0, 17.1.9: the properties follow the feature (D211). */
    run.expression_text = TEXT("system-properties() ! (.(#supports-dtd-validation), "
                               ".(#supports-dtd-attribute-typing))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("false() false()")));
    {
        const sxml_optional_feature dtd_validation = sxml_dtd_validation_feature();
        fixture validating_fixture;
        SXML_TEST_REQUIRE(
            state, fixture_create(&(fixture_options){.failing_allocation_number = 0,
                                                     .optional_features =
                                                         {.optional_features = &dtd_validation,
                                                          .optional_feature_count = 1}},
                                  &validating_fixture) == SXML_STATUS_OK);
        run.expression_text = TEXT("parse-xml('<!DOCTYPE a [<!ELEMENT a EMPTY>]><a/>', "
                                   "{'dtd-validation': true()}) ! name(*)");
        SXML_TEST_EXPECT(state, run_query(&validating_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&validating_fixture, TEXT("\"a\"")));
        run.expression_text = TEXT("system-properties() ! (.(#supports-dtd-validation), "
                                   ".(#supports-dtd-attribute-typing))");
        SXML_TEST_EXPECT(state, run_query(&validating_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&validating_fixture, TEXT("true() true()")));
        run.expression_text = TEXT("parse-xml('<!DOCTYPE a [<!ELEMENT a EMPTY>]><a><b/></a>', "
                                   "{'dtd-validation': true()})");
        SXML_TEST_EXPECT(state,
                         run_query(&validating_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
        SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0007")));
        run.expression_text = TEXT("parse-xml('<a/>', {'dtd-validation': true()})");
        SXML_TEST_EXPECT(state,
                         run_query(&validating_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
        SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0007")));
        SXML_TEST_EXPECT(state, fixture_destroy(&validating_fixture));
    }
    /* trust-external: FODC0016 when an external resource is needed;
       default false (D199). */
    run.expression_text = TEXT("parse-xml('<!DOCTYPE a SYSTEM \"a.dtd\"><a/>')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0016")));
    run.expression_text = TEXT("parse-xml('<!DOCTYPE a SYSTEM \"a.dtd\"><a/>', "
                               "{'trust-external': true()}) ! name(*)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("\"a\"")));
    /* The null resolver of the request means the processor's; another
       resolver replaces it. */
    static const sxml_resource_entry_view no_entries = {.resource_entries = NULL,
                                                        .resource_entry_count = 0};
    run.expression_text = TEXT("doc('works.xml')");
    run.dynamic_context.resource_resolver = sxml_table_resource_resolver(&no_entries);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0002")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_available_documents_are_the_bound_nodes(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    sxml_item document = {.representation = 0};
    SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
                                 test_fixture.processor,
                                 &(sxml_xml_parse_request){.input = TEXT("<local/>")},
                                 &document) == SXML_STATUS_OK);
    const sxml_available_document documents[] = {
        {.document_uri = TEXT("urn:local"), .document_node = document}};
    query_run run = {
        .expression_text = TEXT("doc('urn:local') is ., name(doc('urn:local')/*)"),
        .dynamic_context = {.has_context_value = true,
                            .context_value = sxml_sequence_from_item(document),
                            .available_documents = {.available_documents = documents,
                                                    .available_document_count = 1}}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() \"local\"")));
    /* Two available documents with one URI are not allowed. */
    const sxml_available_document duplicates[] = {
        {.document_uri = TEXT("urn:local"), .document_node = document},
        {.document_uri = TEXT("urn:local"), .document_node = document}};
    run.dynamic_context.available_documents =
        (sxml_available_document_view){.available_documents = duplicates,
                                       .available_document_count = 2};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    sxml_item_release(document);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_clock_is_read_once_per_evaluation(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT("current-dateTime(), implicit-timezone(), "
                                             "current-dateTime() eq current-dateTime()")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state,
                     output_is(&test_fixture,
                               TEXT("xs:dateTimeStamp(\"2026-10-16T19:30:45.5+02:00\") "
                                    "xs:dayTimeDuration(\"PT2H\") true()")));
    /* The evaluation's clock replaces the processor's. */
    const sxml_clock_reading utc_reading = {
        .current_date_time = {.year = 2000, .month = 1, .day = 1, .has_timezone = true},
        .implicit_timezone_offset_minutes = 0};
    run.expression_text = TEXT("current-date()");
    run.dynamic_context.clock = sxml_fixed_clock(&utc_reading);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("xs:date(\"2000-01-01Z\")")));
    /* A reading outside the contract stops the evaluation. */
    const sxml_clock_reading bad_reading = {
        .current_date_time = {.year = 2000, .month = 2, .day = 30, .has_timezone = true},
        .implicit_timezone_offset_minutes = 0};
    run.dynamic_context.clock = sxml_fixed_clock(&bad_reading);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* ---------------------------------------------------- Nested evaluation */

/* A host function whose body evaluates another expression of the same
   processor with its argument as $n. */
typedef struct nested_function {
    const sxml_xpath_expression *expression;
    sxml_name_identifier variable_name;
} nested_function;

static sxml_status call_nested_function(void *state, const sxml_function_call *call,
                                        sxml_sequence *result) {
    const nested_function *function = state;
    const sxml_variable_binding binding = {.variable_name = function->variable_name,
                                           .value = call->arguments.sequences[0]};
    return sxml_xpath_expression_evaluate(
        function->expression,
        &(sxml_xpath_evaluation_request){
            .dynamic_context = {.variable_bindings = {.variable_bindings = &binding,
                                                      .variable_binding_count = 1}},
            .error_record = call->error_record},
        result);
}

static const sxml_function_body_operations nested_function_operations = {
    .call = call_nested_function, .retain = NULL, .release = NULL};

static void test_evaluations_nest(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    const sxml_allocator allocator = fixture_allocator(&test_fixture);
    const sxml_variable_declaration inner_declaration = {
        .variable_name = fixture_name(&test_fixture, TEXT("n")),
        .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                          .occurrence = SXML_OCCURRENCE_EXACTLY_ONE}};
    sxml_xpath_expression *inner = NULL;
    SXML_TEST_REQUIRE(state,
                      sxml_xpath_expression_create(
                          allocator,
                          &(sxml_xpath_expression_configuration){
                              .processor = test_fixture.processor,
                              .expression_text = TEXT("$n * 10 + count(1 to $n)"),
                              .static_context = {.variable_declarations =
                                                     {.variable_declarations = &inner_declaration,
                                                      .variable_declaration_count = 1}}},
                          &inner) == SXML_STATUS_OK);
    sxml_sequence_type signature = {.item_type = {.index = 0},
                                    .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    SXML_TEST_EXPECT(state,
                     sxml_xpath_parse_sequence_type(
                         &(sxml_sequence_type_parse_request){
                             .processor = test_fixture.processor,
                             .sequence_type_text = TEXT("function(xs:integer) as xs:integer")},
                         &signature) == SXML_STATUS_OK);
    nested_function function = {.expression = inner,
                                .variable_name = inner_declaration.variable_name};
    sxml_item function_item = {.representation = 0};
    SXML_TEST_EXPECT(state,
                     sxml_function_item_make(
                         sxml_processor_get_item_heap(test_fixture.processor),
                         &(sxml_function_item_request){
                             .function_name = {.index = 0},
                             .signature = signature.item_type,
                             .function_annotations = {.function_annotations = NULL,
                                                      .function_annotation_count = 0},
                             .captured_values = {.sequences = NULL, .sequence_count = 0},
                             .body = {.state = &function,
                                      .operations = &nested_function_operations}},
                         &function_item) == SXML_STATUS_OK);
    const sxml_variable_declaration outer_declaration = {
        .variable_name = fixture_name(&test_fixture, TEXT("f")),
        .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                          .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}};
    const sxml_variable_binding outer_binding = {.variable_name = outer_declaration.variable_name,
                                                 .value = sxml_sequence_from_item(function_item)};
    query_run run = {
        .expression_text = TEXT("for-each(1 to 3, $f), $f(4)"),
        .static_context = {.variable_declarations = {.variable_declarations = &outer_declaration,
                                                     .variable_declaration_count = 1}},
        .dynamic_context = {.variable_bindings = {.variable_bindings = &outer_binding,
                                                  .variable_binding_count = 1}}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("11 22 33 44")));
    sxml_item_release(function_item);
    sxml_xpath_expression_destroy(inner);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* A function item in a result outlives its expression (D38, D51). */
static void test_function_items_outlive_their_expression(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    const sxml_allocator allocator = fixture_allocator(&test_fixture);
    sxml_xpath_expression *maker = NULL;
    SXML_TEST_REQUIRE(state,
                      sxml_xpath_expression_create(
                          allocator,
                          &(sxml_xpath_expression_configuration){
                              .processor = test_fixture.processor,
                              .expression_text = TEXT("let $k := 5 return function($x) { $x + $k }")},
                          &maker) == SXML_STATUS_OK);
    sxml_sequence closure = sxml_sequence_empty();
    SXML_TEST_EXPECT(state, sxml_xpath_expression_evaluate(
                                maker, &(sxml_xpath_evaluation_request){.error_record = NULL},
                                &closure) == SXML_STATUS_OK);
    sxml_xpath_expression_destroy(maker);
    const sxml_variable_declaration declaration = {
        .variable_name = fixture_name(&test_fixture, TEXT("g")),
        .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                          .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}};
    const sxml_variable_binding binding = {.variable_name = declaration.variable_name,
                                           .value = closure};
    query_run run = {
        .expression_text = TEXT("$g(37)"),
        .static_context = {.variable_declarations = {.variable_declarations = &declaration,
                                                     .variable_declaration_count = 1}},
        .dynamic_context = {.variable_bindings = {.variable_bindings = &binding,
                                                  .variable_binding_count = 1}}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("42")));
    sxml_sequence_release(closure);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* --------------------------------------------------------------- Limits */

static void test_limits_give_limit_exceeded(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state,
                      fixture_create(&(fixture_options){.failing_allocation_number = 0,
                                                        .limits = {.maximum_expression_depth = 20,
                                                                   .maximum_evaluation_depth =
                                                                       50}},
                                     &test_fixture) == SXML_STATUS_OK);
    /* Deep recursion: a limit status, never a stack overflow. */
    query_run run = {.expression_text = TEXT(
                         "let $f := function($n, $self) { if ($n eq 0) then 0 else 1 + "
                         "$self($n - 1, $self) } return $f(100, $f)")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_LIMIT_EXCEEDED);
    run.expression_text = TEXT("let $f := function($n, $self) { if ($n eq 0) then 0 else 1 + "
                               "$self($n - 1, $self) } return $f(10, $f)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("10")));
    run.expression_text = TEXT("((((((((((((((((((((((((((1))))))))))))))))))))))))))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_LIMIT_EXCEEDED);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* Work that allocates little is bounded too (D89, P9). */
static void test_step_bound_stops_long_evaluations(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state,
                      fixture_create(&(fixture_options){.failing_allocation_number = 0,
                                                        .limits = {.maximum_evaluation_step_count =
                                                                       100000}},
                                     &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT("some $x in 1 to 100000000000 satisfies $x = 0")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_LIMIT_EXCEEDED);
    SXML_TEST_EXPECT(state, run.error_record.diagnostic.description.byte_count > 0);
    /* A range compared with one integer is decided from its bounds
       (D115), so it returns at once; a quantifier still steps. */
    run.expression_text = TEXT("some $x in 1 to 100000000000 satisfies $x = -1");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_LIMIT_EXCEEDED);
    run.expression_text = TEXT("-1 = -100000000000 to -1");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true()")));
    /* Library functions that loop without tasks charge what they read
       (D91): joining, sorting, distinct values, deep equality, counting a
       lazy sequence, regular expressions. */
    static const sxml_byte_view charged_expressions[] = {
        SXML_BYTE_VIEW_INITIALIZER("string-length(string-join(1 to 200000))"),
        SXML_BYTE_VIEW_INITIALIZER("count(sort(1 to 200000))"),
        SXML_BYTE_VIEW_INITIALIZER("count(distinct-values(1 to 200000))"),
        SXML_BYTE_VIEW_INITIALIZER("deep-equal(1 to 200000, 1 to 200000)"),
        SXML_BYTE_VIEW_INITIALIZER("matches(string-join(1 to 30000), 'x')"),
        SXML_BYTE_VIEW_INITIALIZER(
            "let $seen := map{0: true()} return count((1 to 200000) ! "
            "(if (not(map:contains($seen, .))) then . else ()))"),
    };
    for (size_t expression_index = 0; expression_index < SXML_TEST_COUNT(charged_expressions);
         expression_index += 1) {
        run.expression_text = charged_expressions[expression_index];
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_LIMIT_EXCEEDED);
    }
    run.expression_text = TEXT("string-length(string-join(1 to 2000)), count(sort(1 to 2000)), "
                               "string-length(string-join(1 to 30000)), "
                               "matches(string-join(1 to 2000), 'x')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("6893 2000 138894 false()")));
    /* The count starts again with every evaluation. */
    run.expression_text = TEXT("sum((1 to 100) ! (. * 2))");
    for (int evaluation_number = 0; evaluation_number < 3; evaluation_number += 1) {
        SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("10100")));
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_default_limits_allow_deep_input(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    /* 2,000 levels of parentheses: within the default of 10,000 (D63). */
    static char text[2 * TEST_NESTING_DEPTH + 1];
    for (size_t index = 0; index < TEST_NESTING_DEPTH; index += 1) {
        text[index] = '(';
        text[2 * TEST_NESTING_DEPTH - index] = ')';
    }
    text[TEST_NESTING_DEPTH] = '7';
    query_run run = {.expression_text = {.bytes = (const uint8_t *)text,
                                         .byte_count = sizeof(text)}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("7")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* --------------------------------------------------------- Sequence types */

static void test_sequence_types_parse_from_text(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    sxml_sequence_type sequence_type = {.item_type = {.index = 0},
                                        .occurrence = SXML_OCCURRENCE_EXACTLY_ONE};
    SXML_TEST_EXPECT(state, sxml_xpath_parse_sequence_type(
                                &(sxml_sequence_type_parse_request){
                                    .processor = test_fixture.processor,
                                    .sequence_type_text = TEXT("xs:integer+")},
                                &sequence_type) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sequence_type.item_type.index ==
                                sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER).index);
    SXML_TEST_EXPECT(state, sequence_type.occurrence == SXML_OCCURRENCE_ONE_OR_MORE);
    sxml_error_record error_record;
    memset(&error_record, 0, sizeof(error_record));
    SXML_TEST_EXPECT(state, sxml_xpath_parse_sequence_type(
                                &(sxml_sequence_type_parse_request){
                                    .processor = test_fixture.processor,
                                    .sequence_type_text = TEXT("q:t"),
                                    .error_record = &error_record},
                                &sequence_type) == SXML_STATUS_STATIC_ERROR);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(error_record.code.local_name, TEXT("XPST0081")));
    SXML_TEST_EXPECT(state, sxml_xpath_parse_sequence_type(
                                &(sxml_sequence_type_parse_request){
                                    .processor = test_fixture.processor,
                                    .sequence_type_text = TEXT("xs:integer+("),
                                    .error_record = &error_record},
                                &sequence_type) == SXML_STATUS_STATIC_ERROR);
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(error_record.code.local_name, TEXT("XPST0003")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* --------------------------------------------------------- Lifecycle */

static void test_expression_lifecycle_checks_its_arguments(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    sxml_memory_requirements requirements = {.byte_count = 0, .alignment = 1};
    SXML_TEST_EXPECT(state, sxml_xpath_expression_memory_requirements(
                                &(sxml_xpath_expression_configuration){.processor = NULL},
                                &requirements) == SXML_STATUS_INVALID_ARGUMENT);
    const sxml_xpath_expression_configuration configuration = {
        .processor = test_fixture.processor, .expression_text = TEXT("1 to 3")};
    SXML_TEST_EXPECT(state, sxml_xpath_expression_memory_requirements(
                                &configuration, &requirements) == SXML_STATUS_OK);
    alignas(16) uint8_t storage[256];
    SXML_TEST_REQUIRE(state, requirements.byte_count <= sizeof(storage) &&
                                 requirements.alignment <= 16);
    sxml_xpath_expression *expression = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_xpath_expression_initialize(
                         (sxml_memory_view){.bytes = storage,
                                            .byte_count = requirements.byte_count - 1},
                         &configuration, &expression) == SXML_STATUS_INSUFFICIENT_MEMORY);
    SXML_TEST_EXPECT(state, expression == NULL);
    SXML_TEST_EXPECT(state,
                     sxml_xpath_expression_initialize(
                         (sxml_memory_view){.bytes = storage, .byte_count = sizeof(storage)},
                         &configuration, &expression) == SXML_STATUS_OK);
    sxml_sequence result = sxml_sequence_empty();
    for (int evaluation_number = 0; evaluation_number < 3; evaluation_number += 1) {
        SXML_TEST_EXPECT(state, sxml_xpath_expression_evaluate(
                                    expression, &(sxml_xpath_evaluation_request){.error_record = NULL},
                                    &result) == SXML_STATUS_OK);
        uint64_t item_count = 0;
        SXML_TEST_EXPECT(state, sxml_sequence_count(result, NULL, &item_count) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, item_count == 3);
        sxml_sequence_release(result);
    }
    sxml_xpath_expression_finalize(expression);
    sxml_xpath_expression_finalize(NULL);
    sxml_xpath_expression_destroy(NULL);
    /* Identifiers the processor did not issue. */
    const sxml_variable_declaration foreign = {
        .variable_name = {.index = 1000000},
        .declared_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                          .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}};
    SXML_TEST_EXPECT(state, sxml_xpath_expression_create(
                                fixture_allocator(&test_fixture),
                                &(sxml_xpath_expression_configuration){
                                    .processor = test_fixture.processor,
                                    .expression_text = TEXT("1"),
                                    .static_context = {.variable_declarations =
                                                           {.variable_declarations = &foreign,
                                                            .variable_declaration_count = 1}}},
                                &expression) == SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* ---------------------------------------------- Allocation failure loops */

/* Runs one compile and evaluation with allocation number failing_number
   failing; returns the status and checks that nothing leaked. */
static sxml_status run_with_failure(sxml_test_state *state, uint64_t failing_number,
                                    sxml_byte_view expression_text) {
    fixture test_fixture;
    sxml_status status = fixture_create(
        &(fixture_options){.failing_allocation_number = failing_number}, &test_fixture);
    if (status == SXML_STATUS_OK) {
        query_run run = {.expression_text = expression_text,
                         .static_context = {.static_base_uri =
                                                TEXT("http://example.com/docs/index.xml")}};
        status = run_query(&test_fixture, &run);
        if (status == SXML_STATUS_OK) {
            SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() 3 \"b\" 2 \"one\" \"two\" \"three\" 1.0e0")));
        }
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
    return status;
}

/* ------------------------------------------------- Packet 2.12 resources */

/* Runs text with the static base URI of the fixture's resources and
   checks its adaptive output, or the error code it raises ("!CODE"). */
static void expect_resource_query(sxml_test_state *state, fixture *test_fixture,
                                  const char *const pair[2]) {
    query_run run = {.expression_text = {.bytes = (const uint8_t *)pair[0],
                                         .byte_count = strlen(pair[0])},
                     .static_context = {.static_base_uri = TEXT("http://example.com/docs/")}};
    const sxml_status status = run_query(test_fixture, &run);
    const char *expected = pair[1];
    if (expected[0] == '!') {
        SXML_TEST_EXPECT(state, status != SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, error_code_is(&run, (sxml_byte_view){
                                                        .bytes = (const uint8_t *)expected + 1,
                                                        .byte_count = strlen(expected) - 1}));
    } else {
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, output_is(test_fixture, (sxml_byte_view){
                                                            .bytes = (const uint8_t *)expected,
                                                            .byte_count = strlen(expected)}));
    }
}

/* fn:unparsed-text and its relatives decode what the resolver serves
   (F&O 4.0, section 17.1). */
static void test_text_resources_decode(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    static const char *const cases[][2] = {
        {"string-to-codepoints(unparsed-text('lines.txt'))",
         "111 110 101 13 10 116 119 111 13 116 104 114 101 101 10"},
        {"string-to-codepoints(unparsed-text('lines.txt', {'normalize-newlines': true()}))",
         "111 110 101 10 116 119 111 10 116 104 114 101 101 10"},
        {"unparsed-text-lines('lines.txt')", "\"one\" \"two\" \"three\""},
        {"unparsed-text('utf16.txt'), unparsed-text('utf16.txt', 'UTF-16')", "\"hi\" \"hi\""},
        {"unparsed-text('utf16.txt', 'utf-8')", "!FOUT1190"},
        {"unparsed-text('latin1.txt')", "!FOUT1200"},
        {"unparsed-text('latin1.txt', 'iso-8859-1')", "\"caf\xC3\xA9\""},
        {"unparsed-text('latin1.txt', {'fallback': true()})", "\"caf\xEF\xBF\xBD\""},
        {"unparsed-text('control.txt')", "!FOUT1190"},
        {"unparsed-text('lines.txt', 'no-such-encoding')", "!FOUT1190"},
        {"unparsed-text('missing.txt')", "!FOUT1170"},
        {"unparsed-text('lines.txt', {'fallback': 'yes'})", "!XPTY0004"},
        {"unparsed-text(())", ""},
        {"unparsed-text-available('lines.txt'), unparsed-text-available('missing.txt'), "
         "unparsed-text-available('latin1.txt'), unparsed-text-available(())",
         "true() false() false() false()"},
        {"string(unparsed-binary('utf16.txt'))", "\"//5oAGkA\""},
        {"unparsed-binary('missing.txt')", "!FOUT1170"},
        {"json-doc('data.json')?a?2 eq 2", "true()"},
        {"json-doc('missing.json')", "!FOUT1170"},
        {"json-doc('lines.txt')", "!FOJS0001"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases); case_index += 1) {
        expect_resource_query(state, &test_fixture, cases[case_index]);
    }
    /* Without a static base URI a relative URI cannot be made absolute. */
    query_run run = {.expression_text = TEXT("unparsed-text('lines.txt')")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOUT1170")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* A resolver of two collections for collection_resolve. */
typedef struct collection_resolver_state {
    size_t resolve_count;
} collection_resolver_state;

/* Serves "http://example.com/c" (two integers), the default collection
   (one string) and the URI collection of "http://example.com/c". */
static sxml_status collection_resolve(void *state, const sxml_resource_request *request,
                                      sxml_resource *resource) {
    collection_resolver_state *resolver_state = state;
    resolver_state->resolve_count += 1;
    sxml_item_heap *item_heap = sxml_processor_get_item_heap(request->processor);
    if (request->resource_kind == SXML_RESOURCE_KIND_COLLECTION &&
        request->is_default_collection) {
        resource->resource_form = SXML_RESOURCE_FORM_SEQUENCE;
        sxml_item item = {.representation = 0};
        const sxml_status status = sxml_atomic_item_make(
            item_heap,
            &(sxml_atomic_item_request){
                .type = {.index = SXML_TYPE_XS_STRING},
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                          .datum_details = {.string = {.utf8 = TEXT("default")}}}},
            &item);
        resource->items = sxml_sequence_from_item(item);
        return status;
    }
    if (!sxml_byte_view_equals(request->absolute_uri, TEXT("http://example.com/c"))) {
        resource->resource_form = SXML_RESOURCE_FORM_NONE;
        return SXML_STATUS_OK;
    }
    resource->resource_form = SXML_RESOURCE_FORM_SEQUENCE;
    if (request->resource_kind == SXML_RESOURCE_KIND_URI_COLLECTION) {
        sxml_item item = {.representation = 0};
        const sxml_status status = sxml_atomic_item_make(
            item_heap,
            &(sxml_atomic_item_request){
                .type = {.index = SXML_TYPE_XS_ANY_URI},
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                          .datum_details = {.string = {.utf8 = TEXT("http://example.com/a")}}}},
            &item);
        resource->items = sxml_sequence_from_item(item);
        return status;
    }
    return sxml_sequence_make_integer_range(
        item_heap, (sxml_integer_range){.first_integer = 1, .last_integer = 2},
        &resource->items);
}

static const sxml_resource_resolver_operations collection_resolver_operations = {
    .resolve = collection_resolve,
    .release = NULL,
};

/* fn:collection and fn:uri-collection read the resolver once per URI in
   an evaluation (F&O 4.0, sections 17.1.3 and 17.1.4). */
static void test_collections_come_from_the_resolver(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    collection_resolver_state resolver_state = {.resolve_count = 0};
    query_run run = {
        .expression_text = TEXT("collection('c'), collection('http://example.com/c'), "
                                "collection(), uri-collection('c') instance of xs:anyURI"),
        .static_context = {.static_base_uri = TEXT("http://example.com/")},
        .dynamic_context = {.resource_resolver = {.state = &resolver_state,
                                                  .operations =
                                                      &collection_resolver_operations}}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1 2 1 2 \"default\" true()")));
    SXML_TEST_EXPECT(state, resolver_state.resolve_count == 3);
    run.expression_text = TEXT("collection('other')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0002")));
    /* The table resolver has no collections. */
    run.dynamic_context = (sxml_dynamic_context_configuration){.has_context_value = false};
    run.expression_text = TEXT("uri-collection()");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODC0002")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* The environment variables and default language of the dynamic context
   (XPath 4.0, section 2.2.2). */
static void test_environment_variables_and_default_language(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
                         "available-environment-variables(), environment-variable('HOME'), "
                         "empty(environment-variable('PATH')), default-language()")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() \"en\"")));
    const sxml_environment_variable variables[] = {
        {.variable_name = TEXT("HOME"), .variable_value = TEXT("/home/x")},
        {.variable_name = TEXT("SHELL"), .variable_value = TEXT("sh")},
    };
    run.dynamic_context = (sxml_dynamic_context_configuration){
        .default_language = TEXT("fr-CA"),
        .environment_variables = {.environment_variables = variables,
                                  .environment_variable_count = 2}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
                                      TEXT("\"HOME\" \"SHELL\" \"/home/x\" true() \"fr-CA\"")));
    run.expression_text = TEXT("default-language() instance of xs:language");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true()")));
    /* Breaches of the dynamic context's rules. */
    run.dynamic_context.default_language = TEXT("not a language");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    run.dynamic_context.default_language = TEXT("en");
    const sxml_environment_variable duplicates[] = {
        {.variable_name = TEXT("A"), .variable_value = TEXT("1")},
        {.variable_name = TEXT("A"), .variable_value = TEXT("2")},
    };
    run.dynamic_context.environment_variables = (sxml_environment_variable_view){
        .environment_variables = duplicates, .environment_variable_count = 2};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* fn:trace and fn:message reach the trace sink: the dynamic context's,
   else the processor's (null: discarded); sxml_stream_trace_sink writes
   one line per event (include/sxml/processor.h). */
static void test_trace_sink_receives_trace_and_message(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    sxml_output_buffer *trace_buffer = NULL;
    SXML_TEST_REQUIRE(state,
                      sxml_output_buffer_create(
                          sxml_default_allocator(),
                          &(sxml_output_buffer_configuration){
                              .allocator = sxml_default_allocator(), .maximum_byte_count = 0},
                          &trace_buffer) == SXML_STATUS_OK);
    const sxml_output_stream trace_stream = sxml_output_buffer_as_output_stream(trace_buffer);
    query_run run = {.expression_text = TEXT("trace((1, 'a'), 'label'), message(('x', 2))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1 \"a\"")));
    run.dynamic_context.trace_sink = sxml_stream_trace_sink(&trace_stream);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1 \"a\"")));
    SXML_TEST_EXPECT(state, sxml_byte_view_equals(sxml_output_buffer_get_bytes(trace_buffer),
                                                  TEXT("label: 1 \"a\"\n\"x\" 2\n")));
    /* A failing sink stops the evaluation with its status. */
    sxml_output_buffer_destroy(trace_buffer);
    SXML_TEST_REQUIRE(state,
                      sxml_output_buffer_create(
                          sxml_default_allocator(),
                          &(sxml_output_buffer_configuration){
                              .allocator = sxml_default_allocator(), .maximum_byte_count = 2},
                          &trace_buffer) == SXML_STATUS_OK);
    const sxml_output_stream small_stream = sxml_output_buffer_as_output_stream(trace_buffer);
    run.dynamic_context.trace_sink = sxml_stream_trace_sink(&small_stream);
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_LIMIT_EXCEEDED);
    sxml_output_buffer_destroy(trace_buffer);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

/* Decimal formats and collations of the static context are checked by
   compilation (include/sxml/xpath.h, D104). */
static void test_static_context_checks_decimal_formats_and_collations(
    sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){.failing_allocation_number = 0},
                                            &test_fixture) == SXML_STATUS_OK);
    const sxml_decimal_format_property good_properties[] = {
        {.property_kind = SXML_DECIMAL_FORMAT_PROPERTY_DECIMAL_SEPARATOR,
         .property_value = TEXT(",")},
        {.property_kind = SXML_DECIMAL_FORMAT_PROPERTY_GROUPING_SEPARATOR,
         .property_value = TEXT(".")},
        {.property_kind = SXML_DECIMAL_FORMAT_PROPERTY_PERCENT, .property_value = TEXT("%:pc")},
    };
    const sxml_decimal_format formats[] = {
        {.format_name = {.index = 0},
         .decimal_format_properties = {.decimal_format_properties = good_properties,
                                       .decimal_format_property_count = 3}},
        {.format_name = fixture_name(&test_fixture, TEXT("other")),
         .decimal_format_properties = {.decimal_format_properties = good_properties + 2,
                                       .decimal_format_property_count = 1}},
    };
    const sxml_collation_binding bindings[] = {
        {.collation_uri = TEXT("http://example.com/my-collation"),
         .target_collation_uri =
             TEXT("http://www.w3.org/2005/xpath-functions/collation/codepoint")},
    };
    query_run run = {
        .expression_text = TEXT("format-number(1234.5, '#.##0,0'), format-number(0.5, '0%', "
                                "'other'), default-collation(), compare('a', 'b')"),
        .static_context = {.decimal_formats = {.decimal_formats = formats,
                                               .decimal_format_count = 2},
                           .default_collation_uri = TEXT("http://example.com/my-collation"),
                           .collation_bindings = {.collation_bindings = bindings,
                                                  .collation_binding_count = 1}}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
                                      TEXT("\"1.234,5\" \"50pc\" "
                                           "\"http://example.com/my-collation\" -1")));
    run.expression_text = TEXT("format-number(1, '0', 'unknown')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FODF1280")));
    run.expression_text = TEXT("1");
    /* Markers that are not distinct. */
    const sxml_decimal_format_property clashing_properties[] = {
        {.property_kind = SXML_DECIMAL_FORMAT_PROPERTY_DECIMAL_SEPARATOR,
         .property_value = TEXT(",")},
    };
    const sxml_decimal_format clashing[] = {
        {.format_name = {.index = 0},
         .decimal_format_properties = {.decimal_format_properties = clashing_properties,
                                       .decimal_format_property_count = 1}},
    };
    run.static_context.decimal_formats =
        (sxml_decimal_format_view){.decimal_formats = clashing, .decimal_format_count = 1};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    /* A kind twice; two formats of one name. */
    const sxml_decimal_format_property twice[] = {good_properties[2], good_properties[2]};
    const sxml_decimal_format repeated[] = {
        {.format_name = {.index = 0},
         .decimal_format_properties = {.decimal_format_properties = twice,
                                       .decimal_format_property_count = 2}},
    };
    run.static_context.decimal_formats =
        (sxml_decimal_format_view){.decimal_formats = repeated, .decimal_format_count = 1};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    const sxml_decimal_format same_names[] = {formats[1], formats[1]};
    run.static_context.decimal_formats =
        (sxml_decimal_format_view){.decimal_formats = same_names, .decimal_format_count = 2};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    run.static_context.decimal_formats =
        (sxml_decimal_format_view){.decimal_formats = NULL, .decimal_format_count = 0};
    /* Unknown collations. */
    run.static_context.default_collation_uri = TEXT("http://example.com/unknown");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    run.static_context.default_collation_uri = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    const sxml_collation_binding bad_bindings[] = {
        {.collation_uri = TEXT("http://example.com/x"),
         .target_collation_uri = TEXT("http://example.com/unknown")},
    };
    run.static_context.collation_bindings = (sxml_collation_binding_view){
        .collation_bindings = bad_bindings, .collation_binding_count = 1};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_compile_and_evaluate_survive_every_allocation_failure(
    sxml_test_state *state) {
    const sxml_byte_view text = TEXT(
        "let $f := function($x) { $x + 1 } return ($f(1) eq 2, "
        "fold-left(1 to 2, 0, op('+')), parse-json('[\"a\",\"b\"]')?2, "
        "count(doc('works.xml')//employee), unparsed-text-lines('lines.txt'), "
        "json-doc('data.json')?a?1)");
    sxml_status status = SXML_STATUS_OUT_OF_MEMORY;
    uint64_t failing_number = 1;
    for (; status != SXML_STATUS_OK && failing_number < 100000; failing_number += 1) {
        status = run_with_failure(state, failing_number, text);
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OK || status == SXML_STATUS_OUT_OF_MEMORY);
        if (status != SXML_STATUS_OK && status != SXML_STATUS_OUT_OF_MEMORY) {
            break;
        }
    }
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, failing_number > 10);
}

static void test_scalar_callbacks_keep_language_semantics(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "fold-left(1 to 5, 0, fn($a, $n) { $a + $n }),"
            "fold-left(reverse(1 to 3), 0, fn($a, $n) { $a * 10 + $n }),"
            "fold-left((true(), false()), true(), fn($a, $n) { $a eq $n }),"
            "fold-left((1, 2.5), 0, fn($a, $n) { $a + $n }),"
            "fold-left((1, 2), 9223372036854775807, fn($a, $n) { $a + $n }),"
            "fold-left((), 'initial', fn($a, $n) { $a + $n })"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("15 321 false() 3.5 9223372036854775810 \"initial\"")));
    run.expression_text = TEXT("fold-left((1, 0), 2, fn($a, $n) { $a idiv $n })");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    run.expression_text = TEXT(
        "(for-each(1 to 3, fn($x) { $x * 2 }), "
        "for-each(4 to 5, fn($x, $position as xs:integer) { $x - $position }), "
        "for-each((1, 2.5), fn($x) { $x + 1 }), "
        "head(for-each(1 to 2, fn($x) { 10 idiv (2 - $x) })))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2 4 6 3 3 2 3.5 10")));
    run.expression_text = TEXT(
        "sum(for-each(reverse(1 to 65), fn($x, $p) { ((($x + $p) * 2 - 1) idiv 2) mod 33 })), "
        "sum(for-each((1 to 67) ! (. * 2), fn($x) { $x - 1 })), "
        "max(for-each(9223372036854775740 to 9223372036854775807, fn($x) { $x * 2 }))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2080 4489 18446744073709551614")));
    run.expression_text = TEXT(
        "let $twice := for-each(1 to 67, fn($x) { $x * 2 }), "
        "$odd := for-each($twice, fn($x) { $x - 1 }) "
        "return ($odd instance of xs:integer+, $odd[34], count(subsequence($odd, 7, 50)), "
        "min($odd), max($odd), avg($odd) eq 67, sum($odd))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() 67 50 1 133 true() 4489")));
    run.expression_text = TEXT("sum(for-each(1 to 65, fn($x) { 256 idiv (65 - $x) }))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_nested_string_values_keep_only_descendant_text(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    enum { SXML_TEST_DEPTH = 320 };
    const char open[] = "<n a='attribute'>a<!--comment-->\xC3\xA9";
    const char close[] = "</n>";
    const char start[] = "<root>";
    const char end[] = "<n><m/>a<!--comment-->\xC3\xA9</n><tail>end</tail></root>";
    const char middle[] = "end";
    uint8_t input[SXML_TEST_DEPTH * (sizeof(open) + sizeof(close) - 2) + sizeof(start) +
                  sizeof(end) + sizeof(middle) - 1];
    memcpy(input, start, sizeof(start) - 1);
    size_t size = sizeof(start) - 1;
    for (size_t level = 0; level < SXML_TEST_DEPTH; ++level) {
        memcpy(input + size, open, sizeof(open) - 1);
        size += sizeof(open) - 1;
    }
    memcpy(input + size, middle, sizeof(middle) - 1);
    size += sizeof(middle) - 1;
    for (size_t level = 0; level < SXML_TEST_DEPTH; ++level) {
        memcpy(input + size, close, sizeof(close) - 1);
        size += sizeof(close) - 1;
    }
    memcpy(input + size, end, sizeof(end) - 1);
    size += sizeof(end) - 1;
    sxml_item document;
    const sxml_xml_parse_request parse = {.input = {.bytes = input, .byte_count = size}};
    SXML_TEST_REQUIRE(state, sxml_processor_parse_document(
        test_fixture.processor, &parse, &document) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $n := /descendant::n return "
            "(string-length(string($n[1])), string-length(string($n[2])), "
            "string-length(data($n[3])), string($n[319]), string($n[320]/@a))"),
        .dynamic_context = {.has_context_value = true,
                            .context_value = sxml_sequence_from_item(document)}};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("643 641 639 \"a\xC3\xA9" "a\xC3\xA9" "end\" \"attribute\"")));
    run.expression_text = TEXT("string-length(string(())), string-length(string(123))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("0 3")));
    run.expression_text = TEXT("string-length(string([1]))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_TYPE_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOTY0014")));
    /* The final n's text ends before the match that crosses into tail. */
    run.expression_text = TEXT("count(/descendant::n[contains(string(.), '\xC3\xA9" "end')])");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("320")));
    run.expression_text = TEXT(
        "(count(/descendant::n[contains(string(.), '\xC3\xA9" "a')]), "
        "count(/descendant::n[contains(string(.), 'comment')]), "
        "contains(string((/descendant::n)[320]), 'a\xC3\xA9'), "
        "contains(string((/descendant::n)[320]), ''))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("319 0 true() true()")));
    run.expression_text = TEXT("contains(string((/descendant::n)[320]), 'A\xC3\xA9')");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("false()")));
    run.static_context.default_collation_uri =
        TEXT("http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true()")));
    sxml_item_release(document);
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_stored_atomic_vectors_keep_annotations(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $values := (10 to 20) ! (. * .), $mixed := (1, true(), 'a') "
            "return ($values instance of xs:integer+, $values instance of xs:integer, "
            "$mixed instance of xs:anyAtomicType*, $mixed instance of xs:integer*, "
            "(xs:int(1), xs:int(2)) instance of xs:integer+, "
            "count($values treat as xs:integer*))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() true() false() true() 11")));
    run.expression_text = TEXT(
        "let $values := (1, 3, 2) ! (. * .) "
        "return (sum($values), avg($values) gt 4, min($values), max($values), "
        "sum((9223372036854775807, 1, -1)), sum((xs:untypedAtomic('2'), 3)))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("14 true() 1 9 9223372036854775807 5.0e0")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_map_build_projects_keys_and_values_in_input_order(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $m := map:build(1 to 67, fn($x, $p) { ($x + $p) mod 4 }, "
            "    fn($x, $p) { $x - $p + 2 * $p }) "
            "return (map:keys($m), head($m(2)), $m(2)[last()], sum($m(2)), count($m(0)))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2 0 2 134 2312 33")));
    run.expression_text = TEXT(
        "map:build(1 to 65, fn($x) { $x mod 2 }, fn($x) { $x idiv (65 - $x) })");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_aggregates_read_stored_integer_parts(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $readings := ((-80 to -20), reverse(10 to 60), "
            "for-each(1 to 35, fn($x) { $x * 3 }), -2, 1) "
            "return ($readings instance of xs:integer+, sum($readings), "
            "min($readings), max($readings), avg($readings) eq 624 div 149)"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() 624 -80 105 true()")));
    run.expression_text = TEXT(
        "(sum((9223372036854775805 to 9223372036854775807, -9223372036854775807)), "
        "sum((1 to 3, xs:untypedAtomic('4'))) eq 10)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("18446744073709551611 true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_callbacks_keep_captured_values(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $offset := 11, $positive := true(), $label := 'x' return ("
            "sum(for-each(1 to 65, fn($x) { $x + $offset })), "
            "sum(for-each(1 to 65, fn($x, $p) { $x - $p + $offset })), "
            "fold-left(1 to 3, 0, fn($a, $x) { if ($positive) then $a + $x + $offset else $a }), "
            "head(for-each(1 to 65, fn($x) { $label || $x })))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2860 715 39 \"x1\"")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_filter_preserves_order_and_prefix_demand(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $limit := 7, $descending := filter(reverse(1 to 67), fn($x, $p) { $p le $limit }) "
            "return (count($descending), head($descending), $descending[last()], sum($descending), "
            "count(filter(1 to 65, fn($x) { true() })), "
            "head(filter(1 to 65, fn($x) { 1 idiv (2 - $x) eq 1 })))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("7 67 61 448 65 1")));
    run.expression_text = TEXT("sum(filter(1 to 65, fn($x) { 1 idiv (65 - $x) eq 0 }))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_quantifiers_preserve_short_circuit_order(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "some(1 to 65, fn($x) { 1 idiv (2 - $x) eq 1 }), "
            "every(1 to 65, fn($x) { 1 idiv (2 - $x) eq 25 }), "
            "every(reverse(1 to 65), fn($x, $p) { $x + $p eq 66 }), "
            "some(1 to 65, fn($x) { $x eq 60 }), "
            "some(1 to 65, fn($x) { $x lt 1 })"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() true() true() false()")));
    run.expression_text = TEXT("some(1 to 65, fn($x) { 1 idiv (65 - $x) eq 9 })");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_map_regions_keep_demand_and_wide_results(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "(sum((1 to 129) ! (. mod 17)), max(reverse(1 to 129) ! ((. mod 31) + 2)), "
            "head((1 to 129) ! (1 idiv (2 - .))), "
            "max((9223372036854775680 to 9223372036854775807) ! (. + 129)))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1007 32 1 9223372036854775936")));
    run.expression_text = TEXT("max((1 to 129) ! (100 idiv (129 - .)))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_scalar_predicate_regions_keep_language_rules(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $selected := (1 to 129)[. mod 31 lt 3] return ("
            "count($selected), sum($selected), count((1 to 129)[. mod 31]), "
            "head((1 to 129)[1 idiv (2 - .) eq 1]), "
            "some $x in 1 to 129 satisfies 1 idiv (2 - $x) eq 1, "
            "every $x in 1 to 129 satisfies 1 idiv (2 - $x) eq 7)"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("14 945 30 1 true() false()")));
    run.expression_text = TEXT("some $x in 1 to 129 satisfies 1 idiv (129 - $x) eq 7");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_DYNAMIC_ERROR);
    SXML_TEST_EXPECT(state, error_code_is(&run, TEXT("FOAR0001")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_singleton_comparisons_keep_types_and_collations(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $root := parse-xml('<root a=\"\xC3\xA9\"><empty/><flat>\xC3\xA9lan</flat>"
            "<nested>\xC3\xA9<x/>lan</nested></root>')/root return ("
            "$root/@a eq '\xC3\xA9', 'a' lt $root/@a, $root/flat = '\xC3\xA9lan', "
            "$root/nested eq '\xC3\xA9lan', $root/empty eq '', "
            "9007199254740993 > 9007199254740992, xs:int(2) eq 2, false() lt true())"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() true() true() true() true() true() true() true()")));
    run.static_context.default_collation_uri =
        TEXT("http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive");
    run.expression_text = TEXT("parse-xml('<root a=\"FOO\"/>')/root/@a eq 'foo'");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_affine_predicates_select_integer_ranges(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $r := -32 to 32, $rev := reverse($r), "
            "$negative := filter($r, fn($x, $p) { 2 * $x lt $p - 33 }), "
            "$without := filter($rev, fn($x) { 2 * $x ne 10 }) "
            "return (count($negative), sum($negative), count($without), sum($without), "
            "head($without), $without[last()], count(filter($r, fn($x) { 2 * $x eq 9 })), "
            "some($r, fn($x) { 2 * $x eq 10 }), every($r, fn($x) { 2 * $x ne 9 }))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("32 -528 64 -5 32 -32 0 true() true()")));
    run.expression_text = TEXT(
        "max(filter(9223372036854775744 to 9223372036854775807, "
        "fn($x) { 2 * $x gt 9223372036854775807 }))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("9223372036854775807")));
    run.expression_text = TEXT(
        "let $r := 1 to 1000000000 return (count($r[. * 3 + 1 <= 900000001]), "
        "every($r, fn($x) { $x * 3 + 1 >= 4 }), "
        "some $x in reverse($r) satisfies 2 * $x = 1000000000, "
        "count($r[. * 2 + 1 = 999999999]))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("300000000 true() true() 1")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_linear_projections_keep_sequence_semantics(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $p := for-each(reverse(1 to 65), fn($x) { $x * 3 + 1 }), "
            "$q := reverse(subsequence($p, 2, 32)), "
            "$constant := for-each(1 to 65, fn($unused) { 7 }), "
            "$subset := filter($p, fn($x) { $x gt 100 }) "
            "return (count($p), $p[3], head($q), $q[last()], min($q), max($q), "
            "sum($q), avg($q) eq 146.5, sum($constant), sum(($p, $constant)), "
            "count($subset), $subset[last()])"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("65 190 100 193 100 193 4688 true() 455 6955 32 103")));
    run.expression_text = TEXT(
        "let $first := for-each(1 to 1000000000, fn($x, $p) { $x * 3 + $p + 5 }), "
        "$second := $first ! (. * 2 - 3), "
        "$third := for $x in $second return $x + 2 "
        "return (count($second), $second[1733], min($second), max($second), sum($second), "
        "sum($third), count($third[. ge 4000000009]))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("1000000000 13871 15 8000000007 4000000011000000000 4000000013000000000 500000001")));
    run.expression_text = TEXT(
        "let $sample := slice(1 to 1000000000, -1, 1, -4), "
        "$scaled := $sample ! (. * 5 + 7), "
        "$few := slice($scaled, -1, -13, -3) "
        "return (count($scaled), min($scaled), max($scaled), sum($scaled), $few)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("250000000 27 5000000007 625000004250000000 27 87 147 207 267")));
    run.expression_text = TEXT(
        "let $p := (1 to 1000000000) ! (. * 3 + 1), "
        "$total := fn($values as xs:decimal*) as xs:decimal { sum($values) } "
        "return ($p instance of xs:decimal*, $p instance of xs:decimal?, $p instance of xs:double*, "
        "$total($p), ($p treat as item()+)[123])");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() false() 1500000002500000000 370")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_modular_predicates_select_integer_progressions(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $r := -50 to 50, "
            "$a := filter($r, fn($x) { ($x * 3 - 1) mod 7 eq -2 }), "
            "$b := filter(reverse($r), fn($x) { ($x * 3 - 1) mod -7 = 2 }), "
            "$c := filter($r, fn($x, $p) { ($x + $p) mod 4 eq 1 }), "
            "$d := filter($r, fn($x) { ($x * 20 + 2) mod 10 eq 2 }), "
            "$e := filter($r, fn($x) { ($x * 20 + 2) mod 10 eq 3 }) "
            "return (count($a), head($a), $a[last()], count($b), head($b), $b[last()], "
            "count($c), head($c), $c[last()], count($d), min($d), count($e))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("7 -47 -5 8 50 1 38 -25 49 51 0 0")));
    run.expression_text = TEXT(
        "let $r := 1 to 1000000000, $v := $r[(. * 14 + 1) mod 35 eq 22] "
        "return (count($v), $v[1733], min($v), max($v), sum($v), "
        "some $x in $r satisfies ($x * 14 + 1) mod 35 eq 20)");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("200000000 8664 4 999999999 100000000300000000 false()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_radix_sort_keeps_integer_order(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $values := (1 to 129) ! (if (. mod 3 eq 0) then -9223372036854775808 "
            "else if (. mod 3 eq 1) then 9223372036854775807 else -1), "
            "$sorted := sort($values), "
            "$ascending := sort(reverse(1 to 1000000000)), "
            "$by-key := sort((3, 1, 2), (), fn($x) { -$x }) "
            "return (count($sorted), $sorted[43], $sorted[44], $sorted[86], $sorted[87], "
            "head($ascending), $ascending[last()], $by-key)"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT(
        "129 -9223372036854775808 -1 -1 9223372036854775807 1 1000000000 3 2 1")));
    run.expression_text = TEXT(
        "let $s := sort(130 to 258, (), fn($x) { $x mod 5 }) "
        "return ($s[1], $s[2], $s[26], $s[27], $s[last()])");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("130 135 255 131 254")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_count_ancestors_after_indexing_multiple_names(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $d := parse-xml('<r>' || string-join((1 to 160) ! "
            "(if (. mod 2 eq 0) then '<n id=\"a\"><m/>' else '<m><n/>')) || "
            "string-join(reverse(1 to 160) ! (if (. mod 2 eq 0) then '</n>' else '</m>')) || '</r>') "
            "return (sum($d/descendant::n ! count(ancestor::n)), "
            "sum($d/descendant::m ! count(ancestor-or-self::m)), "
            "sum($d/descendant::n/@id ! count(ancestor::n)), "
            "sum($d/descendant::n ! count(ancestor::unknown)), "
            "sum($d/descendant::n ! count(ancestor::*)), "
            "sum($d/descendant::m ! count(ancestor-or-self::node())), "
            "sum($d/descendant::n/@id ! count(ancestor-or-self::*)), "
            "sum($d/descendant::n/@id ! count(ancestor-or-self::node())), "
            "$d ! count(ancestor-or-self::node()), $d ! count(ancestor-or-self::*))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("6320 6560 3240 0 12960 13280 6560 6720 1 0")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_modular_series_cross_zero_and_keep_cardinality(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {
        .expression_text = TEXT(
            "let $divisor := -65521, "
            "$r := for-each(-130 to 129, fn($x) { ($x * 193 + 8192) mod $divisor }), "
            "$s := reverse(subsequence($r, 13, 103)), $sorted := sort($r), "
            "$zeros := (1 to 1000000000) ! (. mod 1) "
            "return ($r[97], $s[97], sum($r), sum($s), head($sorted), $sorted[last()], "
            "sum($r ! (. + 1)), count($zeros), sum($zeros))"),
    };
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("1630 -13424 2104830 -488117 -16898 33089 2105090 1000000000 0")));
    run.expression_text = TEXT(
        "let $r := (1 to 1000000000) ! ((. * 104729 + 1) mod 8191) "
        "return (count($r), $r[1733], sum($r), avg($r) eq 4094.999972561, min($r), max($r))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("1000000000 7371 4094999972561 true() 0 8190")));
    run.expression_text = TEXT(
        "let $r := (-130 to 129) ! ((. * 104729 + 1) mod 999983), "
        "$s := reverse(subsequence($r, 17, 81)), $c := (1 to 300) ! ((. * 12 + 7) mod 30) "
        "return (min($r), max($r), min($s), max($s), min($c), max($c), max(($s, $c)))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("-996714 996716 -996714 -6846 1 25 25")));
    run.expression_text = TEXT(
        "let $r := for-each(1 to 1000000000, fn($x) { (+$x * 104729 + 1) mod -8191 }) "
        "return (sum($r), max($r), sum((1 to 1000000000) ! (-.)), "
        "max((-9223372036854775808 to -9223372036854775680) ! (-.)))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("4094999972561 8190 -500000000500000000 9223372036854775808")));
    run.expression_text = TEXT(
        "let $r := (1 to 1000000000) ! ((. * 14 + 1) mod 35), "
        "$hit := $r[. eq 22], $reduced := $r ! (. mod 7) "
        "return (count($hit), sum($hit), max($hit), "
        "some $x in $r satisfies $x eq 20, every($r, fn($x) { $x eq 22 }), "
        "count($reduced), sum($reduced))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture,
        TEXT("200000000 4400000000 22 false() false() 1000000000 1000000000")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_index_of_uses_integer_formula_positions(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $r := (1 to 1000000000) ! ((. * 14 + 1) mod 35), $matches := index-of($r, 22) "
        "return (count($matches), head($matches), $matches[last()], "
        "index-of((1 to 1000000000) ! (. * 3 + 1), 160), "
        "count(index-of((1 to 1000000000) ! (. mod 1), 0)), "
        "index-of(reverse(-9223372036854775808 to -9223372036854775680), -9223372036854775808), "
        "index-of((1 to 200) ! (. * 3 + 1), xs:decimal(4)))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("200000000 4 999999999 53 1000000000 129 1")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_distinct_integer_formulas_keep_first_occurrences(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $r := (-140 to 139) ! (. mod 7), "
        "$odd := (-140 to 139) ! ((. * 2 + 1) mod 4) "
        "return (distinct-values($r), distinct-values(reverse($r)), count(distinct-values($odd)), "
        "all-different((1 to 1000000000) ! (. * 3)), all-equal((1 to 1000000000) ! (. mod 1)))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT(
        "0 -6 -5 -4 -3 -2 -1 1 2 3 4 5 6 6 5 4 3 2 1 0 -1 -2 -3 -4 -5 -6 4 true() true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_general_comparison_uses_compact_integer_bounds(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $signed := (-500000000 to 499999999) ! (. mod 31), "
        "$linear := (1 to 1000000000) ! (1 - . * 3), "
        "$constant := (1 to 1000000000) ! (. mod 1) "
        "return ($signed = -30, -31 = $signed, $signed < -30, 30 <= $signed, "
        "$linear = -11, $linear = -10, $linear >= -2, -2 > $linear, "
        "$constant != 0, 1 != $constant, "
        "((1 to 200) ! (. * 2)) = xs:double(4))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT(
        "true() false() false() true() true() false() true() true() false() true() true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_compare_integer_columns_without_pairwise_conversion(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $even := (1 to 180) ! (. * . * 2), "
        "$odd := (1 to 180) ! (. * . * 2 + 1), "
        "$mixed := for $i in 1 to 180 return if ($i = 150) then 45000 else $i * $i * 2 + 1 "
        "return ($even = $odd, $odd = $mixed, $even = $mixed, $odd < $even, "
        "$even >= $odd, $odd != $mixed, $odd = 45000, 45000 = $even, "
        "(9007199254740992, 9007199254740994) = (9007199254740993, 9007199254740995), "
        "$even = xs:double(45000))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT(
        "false() true() true() true() true() true() false() true() false() true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_loop_reads_an_invariant_scalar_register(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $values := (1 to 1000000000) ! (. * -3 + 1) "
        "return (count($values), sum($values), $values[12345], $values[last()])")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT(
        "1000000000 -1500000000500000000 -37034 -2999999999")));
    run.expression_text = TEXT(
        "let $factor := xs:decimal('1.25'), $items := (1 to 160) ! (. * $factor) "
        "return (count($items), head($items), $items[last()], sum($items))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("160 1.25 200 16100")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_integer_subsequence_search_reuses_matched_prefixes(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $zeros := (1 to 160) ! (. mod 1), "
        "$input := (1 to 160) ! (if (. eq 160) then 2 else 0), "
        "$pattern := (1 to 32) ! (if (. eq 32) then 2 else 0) "
        "return (contains-subsequence($input, $pattern), starts-with-subsequence($input, $pattern), "
        "ends-with-subsequence($input, $pattern), contains-subsequence($zeros, $pattern), "
        "contains-subsequence($zeros, $pattern, fn($a, $b) { ($a mod 2) eq ($b mod 2) }))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() true() false() true()")));
    run.expression_text = TEXT(
        "let $input := (1 to 1000000000) ! (. * 3 + 5), "
        "$suffix := (999999800 to 1000000000) ! (. * 3 + 5) "
        "return (contains-subsequence($input, $suffix), starts-with-subsequence($input, $suffix), "
        "ends-with-subsequence($input, $suffix), contains-subsequence($input, (1 to 200) ! (. * 2)), "
        "contains-subsequence($input, (302, 305, 308)), contains-subsequence($input, (302, 306, 308)))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() true() false() true() false()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_deep_equal_compares_stored_integer_sequences(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $a := (1 to 1000000000) ! (. * 7 mod 29), "
        "$b := (1 to 1000000000) ! ((. * 36 + 29) mod 29), "
        "$range := 1 to 1000000000 "
        "return (deep-equal($a, $b), deep-equal($a, (1 to 1000000000) ! (. * 7 mod 31)), "
        "deep-equal($range, reverse($range)), deep-equal($range, reverse($range), map{'ordered': false()}), "
        "deep-equal(map{'key': $a}, map{'key': $b}), "
        "deep-equal($a, (1 to 900000000) ! (. * 7 mod 29), map{'ordered': false()}))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() false() true() true() false()")));
    run.expression_text = TEXT(
        "let $a := (-30 to 130) ! (. * 7 mod 29), "
        "$b := (-30 to 130) ! ((. * 36) mod 29), "
        "$c := (-30 to 130) ! ((. * 36 + 58) mod 29), "
        "$column := (1 to 200) ! (. * . mod 29) "
        "return (deep-equal($a, $b), deep-equal($a, $c), "
        "deep-equal($column, (1 to 200) ! ((. * . + 29) mod 29)), "
        "deep-equal($column, $column, map{'items-equal': fn($a, $b) { false() }}))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() true() false()")));
    run.expression_text = TEXT(
        "let $options := map{'ordered': false()}, "
        "$a := (1 to 200) ! (. * . mod 23), "
        "$b := (1 to 200) ! ((201 - .) * (201 - .) mod 23), "
        "$c := (1 to 200) ! (if (. eq 10) then 4 else (201 - .) * (201 - .) mod 23), "
        "$range := 1 to 1000000000 "
        "return (deep-equal($a, $b, $options), deep-equal($a, $c, $options), "
        "deep-equal($range ! (. * 3 mod 100), $range ! (. * 7 mod 100), $options), "
        "deep-equal($range ! (. * 4 mod 100), $range ! (. * 4 + 1) ! (. mod 100), $options), "
        "deep-equal((-1000000000 to -1) ! (. * 3 mod 100), "
        "(-1000000000 to -1) ! (. * 7 mod 100), $options))");
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() false() true() false() true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_deep_equal_compares_untyped_xml_records(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $source := '<r><p:item xmlns:p=\"urn:example\" a=\"1\" b=\"2\"><a/>text<!--note--><b/></p:item><z/></r>', "
        "$first := parse-xml($source), $second := parse-xml($source), "
        "$reordered := parse-xml('<r><q:item xmlns:q=\"urn:example\" b=\"2\" a=\"1\"><a/>text<!--note--><b/></q:item><z/></r>') "
        "return (deep-equal($first, $second), deep-equal($first, $reordered), "
        "deep-equal($first, $reordered, map{'namespace-prefixes': true()}), "
        "deep-equal($first, parse-xml(replace($source, 'text', 'changed'))), "
        "deep-equal($first, $second, map{'items-equal': fn($a,$b) { false() }}))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() true() false() false() false()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_binary_floating_point_reductions_preserve_order(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $float := (1 to 200) ! xs:float(0.125), "
        "$ordered := (1 to 200) ! (if (. eq 1) then 1e16 else if (. eq 200) then -1e16 else 1e0), "
        "$zeros := (1 to 200) ! xs:double('-0'), "
        "$nonfinite := (1 to 200) ! (if (. eq 100) then xs:double('INF') else xs:double('-INF')) "
        "return (sum($float) instance of xs:float, avg($float) instance of xs:float, "
        "sum($float) eq xs:float(25), avg($float) eq xs:float(0.125), "
        "sum($ordered) eq 0e0, 1e0 div sum($zeros) eq xs:double('-INF'), is-NaN(sum($nonfinite)), "
        "min($float) instance of xs:float, max($ordered) eq 1e16, "
        "1e0 div min($zeros) eq xs:double('-INF'), max($nonfinite) eq xs:double('INF'))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("true() true() true() true() true() true() true() "
                                                        "true() true() true() true()")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_wildcard_axes_preserve_node_types_and_order(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $doc := parse-xml('<r xmlns:n=\"urn:n\"><a x=\"1\"><c/></a><!--skip--><n:b y=\"2\" z=\"3\"/></r>'), "
        "$children := $doc/r/*, $attributes := $children/@*, "
        "$descendants := ($doc/r, $doc/r/a)/descendant-or-self::* "
        "return (count($children treat as element()*), count($attributes treat as attribute()*), "
        "$children instance of element(a)*, $attributes instance of element()*, "
        "string-join($descendants ! local-name(.), ','), string-join($attributes ! string(.), ','), "
        "count($doc/r/Q{urn:n}*), count(jtree(map{'a': 1, 'b': 2})/*))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("2 3 false() false() \"r,a,c,b\" \"1,2,3\" 1 2")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_descendant_counts_use_preorder_intervals(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $doc := parse-xml(string-join(((1 to 193) ! '<n a=\"1\">', "
        "'<!--tail--><?check ok?>x', (1 to 193) ! '</n>'))), "
        "$nodes := $doc/descendant::n, $attr := $doc/n/@a "
        "return (count($doc/descendant::node()), sum($nodes ! count(descendant::*)), "
        "sum($nodes ! count(descendant::node())), sum($nodes ! count(descendant::n)), "
        "count($attr/descendant-or-self::node()), count($attr/descendant-or-self::*), "
        "count($doc/descendant-or-self::node()))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("196 18528 19107 18528 1 0 197")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static void test_id_index_preserves_document_order_and_first_match(sxml_test_state *state) {
    fixture test_fixture;
    SXML_TEST_REQUIRE(state, fixture_create(&(fixture_options){0}, &test_fixture) == SXML_STATUS_OK);
    query_run run = {.expression_text = TEXT(
        "let $doc := parse-xml('<r>' || string-join((1 to 140) ! "
        "('<v xml:id=\"n' || . || '\" value=\"' || . || '\"/>')) || "
        "'<v xml:id=\"n10\" value=\"later\"/></r>'), "
        "$missing := (1 to 10) ! id('missing' || ., $doc) "
        "return (count($missing), string(id('n10', $doc)/@value), "
        "string(element-with-id('n140', $doc)/@value), "
        "string-join(id(('n5 n1', 'n5', 'invalid:name'), $doc)/@value ! string(.), ','))")};
    SXML_TEST_EXPECT(state, run_query(&test_fixture, &run) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, output_is(&test_fixture, TEXT("0 \"10\" \"140\" \"1,5\"")));
    SXML_TEST_EXPECT(state, fixture_destroy(&test_fixture));
}

static const sxml_test_case xpath_test_cases[] = {
    {.name = "id_index_preserves_document_order_and_first_match",
     .function = test_id_index_preserves_document_order_and_first_match},
    {.name = "descendant_counts_use_preorder_intervals", .function = test_descendant_counts_use_preorder_intervals},
    {.name = "wildcard_axes_preserve_node_types_and_order",
     .function = test_wildcard_axes_preserve_node_types_and_order},
    {.name = "binary_floating_point_reductions_preserve_order",
     .function = test_binary_floating_point_reductions_preserve_order},
    {.name = "deep_equal_compares_untyped_xml_records", .function = test_deep_equal_compares_untyped_xml_records},
    {.name = "deep_equal_compares_stored_integer_sequences",
     .function = test_deep_equal_compares_stored_integer_sequences},
    {.name = "integer_subsequence_search_reuses_matched_prefixes",
     .function = test_integer_subsequence_search_reuses_matched_prefixes},
    {.name = "loop_reads_an_invariant_scalar_register",
     .function = test_loop_reads_an_invariant_scalar_register},
    {.name = "compare_integer_columns_without_pairwise_conversion",
     .function = test_compare_integer_columns_without_pairwise_conversion},
    {.name = "general_comparison_uses_compact_integer_bounds",
     .function = test_general_comparison_uses_compact_integer_bounds},
    {.name = "distinct_integer_formulas_keep_first_occurrences",
     .function = test_distinct_integer_formulas_keep_first_occurrences},
    {.name = "index_of_uses_integer_formula_positions",
     .function = test_index_of_uses_integer_formula_positions},
    {.name = "modular_series_cross_zero_and_keep_cardinality",
     .function = test_modular_series_cross_zero_and_keep_cardinality},
    {.name = "count_ancestors_after_indexing_multiple_names",
     .function = test_count_ancestors_after_indexing_multiple_names},
    {.name = "radix_sort_keeps_integer_order", .function = test_radix_sort_keeps_integer_order},
    {.name = "modular_predicates_select_integer_progressions",
     .function = test_modular_predicates_select_integer_progressions},
    {.name = "linear_projections_keep_sequence_semantics",
     .function = test_linear_projections_keep_sequence_semantics},
    {.name = "slice_queries_round_trip", .function = test_slice_queries_round_trip},
    {.name = "positional_filters_read_the_known_size", .function = test_positional_filters_read_the_known_size},
    {.name = "aggregates_read_integer_range_bounds", .function = test_aggregates_read_integer_range_bounds},
    {.name = "integer_reduction_keeps_fallback_semantics", .function = test_integer_reduction_keeps_fallback_semantics},
    {.name = "scalar_callbacks_keep_language_semantics", .function = test_scalar_callbacks_keep_language_semantics},
    {.name = "nested_string_values_keep_only_descendant_text",
     .function = test_nested_string_values_keep_only_descendant_text},
    {.name = "stored_atomic_vectors_keep_annotations",
     .function = test_stored_atomic_vectors_keep_annotations},
    {.name = "map_build_projects_keys_and_values_in_input_order",
     .function = test_map_build_projects_keys_and_values_in_input_order},
    {.name = "aggregates_read_stored_integer_parts",
     .function = test_aggregates_read_stored_integer_parts},
    {.name = "scalar_callbacks_keep_captured_values",
     .function = test_scalar_callbacks_keep_captured_values},
    {.name = "scalar_filter_preserves_order_and_prefix_demand",
     .function = test_scalar_filter_preserves_order_and_prefix_demand},
    {.name = "scalar_quantifiers_preserve_short_circuit_order",
     .function = test_scalar_quantifiers_preserve_short_circuit_order},
    {.name = "scalar_map_regions_keep_demand_and_wide_results",
     .function = test_scalar_map_regions_keep_demand_and_wide_results},
    {.name = "scalar_predicate_regions_keep_language_rules",
     .function = test_scalar_predicate_regions_keep_language_rules},
    {.name = "singleton_comparisons_keep_types_and_collations",
     .function = test_singleton_comparisons_keep_types_and_collations},
    {.name = "affine_predicates_select_integer_ranges",
     .function = test_affine_predicates_select_integer_ranges},
    {.name = "static_context_binds_namespaces_and_variables",
     .function = test_static_context_binds_namespaces_and_variables},
    {.name = "static_base_uri_reaches_functions",
     .function = test_static_base_uri_reaches_functions},
    {.name = "static_base_uri_is_lexical", .function = test_static_base_uri_is_lexical},
    {.name = "library_functions_of_packet_1_23b",
     .function = test_library_functions_of_packet_1_23b},
    {.name = "context_value_is_a_parsed_document",
     .function = test_context_value_is_a_parsed_document},
    {.name = "reusable_attribute_index", .function = test_reusable_attribute_index},
    {.name = "forward_path_cache_keeps_tree_and_node_identity",
     .function = test_forward_path_cache_keeps_tree_and_node_identity},
    {.name = "indexed_descendant_ranges", .function = test_indexed_descendant_ranges},
    {.name = "doc_is_stable_and_resolves_through_the_resolver",
     .function = test_doc_is_stable_and_resolves_through_the_resolver},
    {.name = "available_documents_are_the_bound_nodes",
     .function = test_available_documents_are_the_bound_nodes},
    {.name = "clock_is_read_once_per_evaluation",
     .function = test_clock_is_read_once_per_evaluation},
    {.name = "evaluations_nest", .function = test_evaluations_nest},
    {.name = "function_items_outlive_their_expression",
     .function = test_function_items_outlive_their_expression},
    {.name = "limits_give_limit_exceeded", .function = test_limits_give_limit_exceeded},
    {.name = "step_bound_stops_long_evaluations",
     .function = test_step_bound_stops_long_evaluations},
    {.name = "default_limits_allow_deep_input", .function = test_default_limits_allow_deep_input},
    {.name = "sequence_types_parse_from_text",
     .function = test_sequence_types_parse_from_text},
    {.name = "expression_lifecycle_checks_its_arguments",
     .function = test_expression_lifecycle_checks_its_arguments},
    {.name = "text_resources_decode", .function = test_text_resources_decode},
    {.name = "collections_come_from_the_resolver",
     .function = test_collections_come_from_the_resolver},
    {.name = "environment_variables_and_default_language",
     .function = test_environment_variables_and_default_language},
    {.name = "trace_sink_receives_trace_and_message",
     .function = test_trace_sink_receives_trace_and_message},
    {.name = "static_context_checks_decimal_formats_and_collations",
     .function = test_static_context_checks_decimal_formats_and_collations},
    {.name = "compile_and_evaluate_survive_every_allocation_failure",
     .function = test_compile_and_evaluate_survive_every_allocation_failure},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){
            .name = "xpath",
            .cases = xpath_test_cases,
            .case_count = SXML_TEST_COUNT(xpath_test_cases),
        },
        (sxml_test_command_line){
            .argument_count = argument_count,
            .arguments = arguments,
        });
}
