/*
 * Tests for group by and window clauses (src/xquery_lower_window.c,
 * src/xquery_flwor.c, src/xquery_flwor_internal.h; D55, D126, packet 3.8).
 *
 * Golden file: tests/xquery_lower_construct_test.c (fixture, golden IR
 * text, values written by the adaptive method, static error codes,
 * allocation-failure loops). Every case checks that the counting
 * allocator got every block back.
 */
#include "evaluator_internal.h"
#include "processor_internal.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "test_runner.h"
#include "xquery_lower_internal.h"

#include <stdalign.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------ Fixture */

typedef struct fixture {
    sxml_processor *processor;
    sxml_counting_allocator *counting_allocator;
    alignas(16) uint8_t counting_storage[256];
} fixture;

static sxml_allocator fixture_allocator(const fixture *test_fixture) {
    return sxml_counting_allocator_as_allocator(test_fixture->counting_allocator);
}

static sxml_status fixture_create(uint64_t failing_allocation_number, fixture *test_fixture) {
    *test_fixture = (fixture){.processor = NULL, .counting_allocator = NULL};
    sxml_status status = sxml_counting_allocator_initialize(
        (sxml_memory_view){.bytes = test_fixture->counting_storage,
                           .byte_count = sizeof(test_fixture->counting_storage)},
        &(sxml_counting_allocator_configuration){.backing_allocator = sxml_default_allocator(),
                                                 .failing_allocation_number =
                                                     failing_allocation_number},
        &test_fixture->counting_allocator);
    if (status == SXML_STATUS_OK) {
        status = sxml_processor_create(
            sxml_default_allocator(),
            &(sxml_processor_configuration){.allocator = sxml_default_allocator()},
            &test_fixture->processor);
    }
    return status;
}

static void fixture_destroy(fixture *test_fixture) {
    sxml_processor_destroy(test_fixture->processor);
    sxml_counting_allocator_finalize(test_fixture->counting_allocator);
}

static bool fixture_released_everything(const fixture *test_fixture) {
    return sxml_counting_allocator_read_counts(test_fixture->counting_allocator)
               .live_allocation_count == 0;
}

/* What compiling (and evaluating) one query gave. */
typedef struct query_outcome {
    sxml_status status;
    sxml_error_record error_record;
    /* The compiled unit, owned; NULL after a failure. */
    sxml_ir_unit *unit;
    char text[8192];
} query_outcome;

/* Compiles query into outcome->unit. */
static sxml_status compile_query(fixture *test_fixture, const char *query, query_outcome *outcome) {
    sxml_processor *processor = test_fixture->processor;
    const sxml_xpath_static_context static_context = {
        .item_heap = processor->item_heap,
        .allocator = fixture_allocator(test_fixture),
        .function_table = sxml_processor_get_function_table(processor)};
    memset(&outcome->error_record, 0, sizeof(outcome->error_record));
    outcome->text[0] = '\0';
    outcome->unit = NULL;
    return sxml_xquery_compile(
        &(sxml_xpath_compile_request){
            .expression_text = {.bytes = (const uint8_t *)query, .byte_count = strlen(query)},
            .source_name = SXML_BYTE_VIEW_FROM_LITERAL("test.xq"),
            .static_context = &static_context,
            .error_record = &outcome->error_record},
        &outcome->unit);
}

/* Compiles query and writes the unit's IR text to outcome. */
static void write_query_text(fixture *test_fixture, const char *query, query_outcome *outcome) {
    outcome->status = compile_query(test_fixture, query, outcome);
    sxml_ir_unit *unit = outcome->unit;
    if (outcome->status != SXML_STATUS_OK) {
        return;
    }
    size_t byte_count = 0;
    outcome->status =
        sxml_ir_unit_write_text(unit,
                                (sxml_memory_view){.bytes = (uint8_t *)outcome->text,
                                                   .byte_count = sizeof(outcome->text) - 1},
                                &byte_count);
    if (outcome->status == SXML_STATUS_OK) {
        outcome->text[byte_count] = '\0';
    }
    sxml_ir_unit_release(unit);
}

/* Writes value by the adaptive method into outcome->text. */
static sxml_status serialize_value(fixture *test_fixture, sxml_sequence value,
                                   query_outcome *outcome) {
    sxml_output_buffer *output_buffer = NULL;
    sxml_status status = sxml_output_buffer_create(
        fixture_allocator(test_fixture),
        &(sxml_output_buffer_configuration){.allocator = fixture_allocator(test_fixture),
                                            .maximum_byte_count = sizeof(outcome->text) - 1},
        &output_buffer);
    if (status == SXML_STATUS_OK) {
        status = sxml_serialize_sequence(
            test_fixture->processor->item_heap,
            &(sxml_serialization_request){
                .value = value,
                .serialization_parameters = {.serialization_method =
                                                 SXML_SERIALIZATION_METHOD_ADAPTIVE,
                                             .has_item_separator = true,
                                             .item_separator = SXML_BYTE_VIEW_FROM_LITERAL(" ")},
                .error_record = &outcome->error_record},
            sxml_output_buffer_as_output_stream(output_buffer));
    }
    if (status == SXML_STATUS_OK) {
        const sxml_byte_view bytes = sxml_output_buffer_get_bytes(output_buffer);
        if (bytes.byte_count > 0) {
            memcpy(outcome->text, bytes.bytes, bytes.byte_count);
        }
        outcome->text[bytes.byte_count] = '\0';
    }
    sxml_output_buffer_destroy(output_buffer);
    return status;
}

/* Compiles and evaluates query; outcome->text is the value written, or
   "error:CODE" for an error with a code. */
static void evaluate_query(fixture *test_fixture, const char *query, query_outcome *outcome) {
    outcome->status = compile_query(test_fixture, query, outcome);
    sxml_ir_unit *unit = outcome->unit;
    sxml_dynamic_context *dynamic_context = NULL;
    if (outcome->status == SXML_STATUS_OK) {
        outcome->status = sxml_dynamic_context_create(
            fixture_allocator(test_fixture),
            &(sxml_evaluator_configuration){
                .item_heap = test_fixture->processor->item_heap,
                .allocator = fixture_allocator(test_fixture),
                .function_table = sxml_processor_get_function_table(test_fixture->processor)},
            &dynamic_context);
    }
    sxml_sequence value = sxml_sequence_empty();
    if (outcome->status == SXML_STATUS_OK) {
        outcome->status = sxml_evaluator_evaluate(
            dynamic_context,
            &(sxml_evaluation_request){.unit = unit,
                                       .has_context_value = false,
                                       .context_value = sxml_sequence_empty(),
                                       .global_values = {.slots = NULL, .slot_count = 0},
                                       .static_base_uri = {.bytes = NULL, .byte_count = 0},
                                       .error_record = &outcome->error_record},
            &value);
    }
    if (outcome->status == SXML_STATUS_OK) {
        outcome->status = serialize_value(test_fixture, value, outcome);
    }
    if (outcome->status != SXML_STATUS_OK && sxml_status_has_error_record(outcome->status)) {
        const sxml_byte_view code = outcome->error_record.code.local_name;
        (void)snprintf(outcome->text, sizeof(outcome->text), "error:%.*s", (int)code.byte_count,
                       (const char *)code.bytes);
    }
    sxml_sequence_release(value);
    sxml_dynamic_context_destroy(dynamic_context);
    sxml_ir_unit_release(unit);
    sxml_item_heap_clear_raised_error(test_fixture->processor->item_heap);
}

/* ------------------------------------------------------- Golden text */

typedef struct golden_case {
    const char *query;
    const char *expected_text;
} golden_case;

static const golden_case golden_cases[] = {
    {"for $x in (1, 2) let $c := 7 group by $k := $x mod 2 collation 'http://www.w3.org/2005/xpath-functions/collation/codepoint' return ($k, $c)",
     "(function 1 main (parameters 0) (captures) (slots 12)\n"
     "  (let $1 (sequence 1 2)\n"
     "    (let $5 (map $1 (focus $2 _ _)\n"
     "              (let $3 (binary modulo $2 2)\n"
     "                (let $4 (coerce $3 xs:anyAtomicType? variable)\n"
     "                  (array-constructor square $2 7 $4))))\n"
     "      (let $6 (sequence 3)\n"
     "        (let $7 (sequence \"http://www.w3.org/2005/xpath-functions/collation/codepoint\")\n"
     "          (let $8 (static-call Q{}group-by#3 $5 $6 $7)\n"
     "            (map $8 (focus $9 _ _)\n"
     "              (let $10 (lookup $9 1)\n"
     "                (let $11 (lookup $9 2)\n"
     "                  (let $12 (lookup $9 3)\n"
     "                    (sequence $12 $11)))))))))))\n"},
    {"for $n in (2, 3) for tumbling window $w in 1 to 6 start $s at $p when $s mod $n = 1 only end $e when $e - $s eq . return count($w)",
     "(function 1 main (parameters 0) (captures) (slots 14) (focus $5 _ _)\n"
     "  (let $1 (sequence 2 3)\n"
     "    (let $13 (quantified some $14 $1\n"
     "               true())\n"
     "      (let $3 (conditional $13\n"
     "                (binary range 1 6)\n"
     "                (sequence))\n"
     "        (map $1 (focus $2 _ _)\n"
     "          (let $4 (function-definition 2)\n"
     "            (let $6 (function-definition 3)\n"
     "              (let $7 (static-call Q{}window#4 $3 $4 $6 6)\n"
     "                (map $7 (focus $8 _ _)\n"
     "                  (let $9 (lookup $8 1)\n"
     "                    (let $10 (lookup $8 2)\n"
     "                      (let $11 (lookup $8 3)\n"
     "                        (let $12 (lookup $8 6)\n"
     "                          (static-call fn:count#1 $9))))))))))))))\n"
     "(function 2 anonymous (parameters 4) (captures $2) (slots 10)\n"
     "  (let $9 (binary modulo $1 $5)\n"
     "    (let $10 (binary general-equal $9 1)\n"
     "      $10)))\n"
     "(function 3 anonymous (parameters 8) (captures $5) (slots 14)\n"
     "  (let $13 $9\n"
     "    (let $12 (binary subtract $5 $1)\n"
     "      (let $14 (binary value-equal $12 $13)\n"
     "        $14))))\n"},
    {"for sliding window $w in (1, 2) start when true() end next $x when empty($x) return $w",
     "(function 1 main (parameters 0) (captures) (slots 7)\n"
     "  (let $1 (sequence 1 2)\n"
     "    (let $2 (function-definition 2)\n"
     "      (let $3 (function-definition 3)\n"
     "        (let $4 (static-call Q{}window#4 $1 $2 $3 3)\n"
     "          (map $4 (focus $5 _ _)\n"
     "            (let $6 (lookup $5 1)\n"
     "              (let $7 (lookup $5 9)\n"
     "                $6))))))))\n"
     "(function 2 anonymous (parameters 4) (captures) (slots 8)\n"
     "  (let $8 (static-call fn:true#0)\n"
     "    $8))\n"
     "(function 3 anonymous (parameters 8) (captures) (slots 12)\n"
     "  (let $12 (static-call fn:empty#1 $8)\n"
     "    $12))\n"},
};

static void test_queries_match_golden_text(sxml_test_state *state) {
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(golden_cases); case_index += 1) {
        static fixture test_fixture;
        static query_outcome outcome;
        SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
        write_query_text(&test_fixture, golden_cases[case_index].query, &outcome);
        const bool matches = outcome.status == SXML_STATUS_OK &&
                             strcmp(outcome.text, golden_cases[case_index].expected_text) == 0;
        if (!matches) {
            (void)fprintf(
                stderr, "query %s\nstatus %d %.*s\ngot:\n%s\n", golden_cases[case_index].query,
                (int)outcome.status, (int)outcome.error_record.diagnostic.description.byte_count,
                (const char *)outcome.error_record.diagnostic.description.bytes, outcome.text);
        }
        SXML_TEST_EXPECT(state, matches);
        SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
        fixture_destroy(&test_fixture);
    }
}

/* ---------------------------------------------------------- Values */

typedef struct value_case {
    const char *query;
    /* The value written by the adaptive method, or "error:CODE". */
    const char *expected;
} value_case;

static const value_case value_cases[] = {
    {"declare function local:offset($source, $left, $right) { $source ! (. + ($left + $right)) }; "
     "let $zero := (1 to 140) ! (xs:double(.) - xs:double(.)), "
     "$wide := xs:integer('9007199254740993'), "
     "$promoted := local:offset($zero, 0e0, $wide), $exact := local:offset($zero, $wide, 1), "
     "$independent := $zero ! 7 "
     "return (max($promoted) eq 9007199254740992e0, max($exact) eq 9007199254740994e0, "
     "$independent instance of xs:integer*)",
     "true() true() true()"},
    {"declare function local:scale($source, $scale) { $source ! (. div $scale) }; "
     "let $source := for $i in 1 to 140 return if ($i eq 1) then -0e0 else xs:double($i), "
     "$halves := local:scale($source, 2e0), $mixed := local:scale($source, 2), "
     "$infinite := local:scale($source, 0e0) "
     "return (deep-equal($halves, $mixed), 1e0 div $halves[1] lt 0e0, "
     "$halves[last()] eq 70e0, not($infinite[1] eq $infinite[1]), $infinite[2] eq xs:double('INF'))",
     "true() true() true() true() true()"},
    {"let $doc := document {<top><row id='first'><leaf/></row><!-- split -->"
     "<row id='middle'><leaf/></row><row id='last'/></top>}, "
     "$middle := $doc/top/row[2] "
     "return ($middle ! count(preceding::row), $middle/@id ! count(following::*), "
     "$middle/@id ! count(following-or-self::node()), $middle/leaf ! count(preceding::node()), "
     "$middle/leaf ! count(preceding-or-self::*), $doc/top/row[last()] ! count(following::node()), "
     "$middle ! (preceding::row[last()]/@id ! string()), "
     "$middle/@id ! (following::row[last()]/@id ! string()), "
     "$doc/top/row[1] ! (preceding-or-self::row[last()]/@id ! string()))",
     "1 2 3 3 3 0 \"first\" \"last\" \"first\""},
    {"declare namespace t = 'urn:sibling'; "
     "let $root := document {<top><t:row/><!-- break -->text"
     "<row id='target'><t:row/></row><t:row/></top>}, $row := $root/top/row "
     "return ($row ! count(preceding-sibling::node()), "
     "$row ! count(preceding-sibling::t:row), $row ! count(following-sibling::t:row), "
     "$row ! count(preceding-sibling-or-self::*), $row ! count(following-sibling-or-self::*), "
     "$row/@id ! count(preceding-sibling::node()), "
     "$row/@id ! count(following-sibling-or-self::node()), "
     "$root ! count(preceding-sibling-or-self::node()))",
     "3 1 1 2 2 0 1 1"},
    {"declare namespace t = 'urn:axis-count'; "
     "let $doc := document {<top t:key='first' other='second'>"
     "<t:a><leaf/></t:a><a><leaf/></a><!-- split -->text<t:a/></top>} "
     "return $doc/top ! (count(child::node()), count(child::*), count(child::t:a), "
     "count(attribute::*), count(attribute::node()), count(attribute::t:key), "
     "count(attribute::key), count(attribute::t:missing), "
     "@other ! (count(child::node()), count(attribute::*)), "
     "count((child::t:a, child::a)/child::leaf), count(child::t:a[1]/child::leaf))",
     "5 3 2 2 2 1 0 0 0 0 2 1"},
    {"declare namespace t = 'urn:axis-span'; "
     "let $root := <top><p t:key='a'><p t:key='b'><leaf/></p><!-- split --></p><p other='c'><leaf/></p></top>, "
     "$parents := $root/descendant::p "
     "return (count($parents/child::node()), count($parents/child::*), count($parents/child::leaf), "
     "count($parents/attribute::*), count($parents/attribute::t:key), "
     "count(($parents, $parents)/child::node()), count(reverse($parents)/attribute::t:key))",
     "4 3 2 3 2 4 2"},
    {"declare namespace t = 'urn:sibling'; "
     "let $root := <top>{for $i in 1 to 300 return "
     "if ($i mod 2 eq 1) then <t:row/> else <row><t:row/></row>}</top>, $rows := $root/* "
     "return every $i in 1 to 32 satisfies let $position := $i * 9 "
     "return $rows[$position] ! (count(preceding-sibling::t:row) eq $position idiv 2 "
     "and count(following-sibling::*) eq 300 - $position "
     "and count(preceding-sibling::node()) eq $position - 1)",
     "true()"},
    {"declare namespace t = 'urn:sibling-last'; "
     "let $root := <top><outer><t:row id='nested'/></outer><t:row id='earliest'/><t:row id='near'/>"
     "<!-- split --><reference id='ref'/><t:row id='later'/><t:row id='latest'/><other id='final'/></top>, "
     "$reference := $root/reference "
     "return ($reference ! string(preceding-sibling::t:row[last()]/@id), "
     "$reference ! string(following-sibling::t:row[last()]/@id), "
     "$reference ! string(following-sibling::*[last()]/@id), "
     "$root/t:row[1] ! string(preceding-sibling-or-self::t:row[last()]/@id), "
     "$root/t:row[last()] ! string(following-sibling-or-self::t:row[last()]/@id), "
     "$reference/@id ! empty(preceding-sibling::*[last()]), "
     "$root ! string(preceding-sibling-or-self::*[last()]/name()))",
     "\"earliest\" \"latest\" \"final\" \"earliest\" \"latest\" true() \"top\""},
    {"let $nodes := <root>{(1 to 1024) ! <row value='{.}'/>}</root>/row, "
     "$left := subsequence($nodes, 20, 800), $right := subsequence($nodes, 200, 800), "
     "$inside := subsequence($nodes, 400, 100), $prefix := subsequence($nodes, 1, 200), "
     "$adjacent := subsequence($nodes, 201, 200), $distant := subsequence($nodes, 700, 200) "
     "return (count($left intersect $right), head($left intersect $right) is $nodes[200], "
     "($left union $right)[last()] is $nodes[999], count($left except $right), "
     "head($right except $left) is $nodes[820], count($left except $inside), "
     "empty($inside except $left), count($prefix union $adjacent), count($prefix union $distant), "
     "empty($prefix intersect $distant), count($nodes intersect $right))",
     "620 true() true() 180 true() 700 true() 400 400 true() 800"},
    {"let $nodes := <root>{(1 to 4096) ! <row value='{.}'/>}</root>/row, "
     "$universe := subsequence($nodes, 201, 3600), $gap := subsequence($nodes, 1301, 1200), "
     "$outside := $universe except $gap, $window := subsequence($nodes, 401, 3200), "
     "$common := $outside intersect $window "
     "return (count($outside), count($common), count($outside union $gap), "
     "count($outside except $window), ($outside union $gap)[last()] is $nodes[3800], "
     "$common[900] is $nodes[1300], $common[901] is $nodes[2501], "
     "count(($window, $universe) union $gap), count($common/self::row))",
     "2400 2000 3600 400 true() true() true() 3600 2000"},
    {"let $output := (3037000490 to 3037000620) ! (. * . - 7) "
     "return ($output[1], $output[11], $output[12], $output[last()])",
     "9223371976260240093 9223372037000249993 9223372043074250994 9223372765880384393"},
    {"let $ascending := 1 to 160, $descending := reverse($ascending) "
     "return (sum($ascending ! (let $x := . + 1 return $x * $x * $x - 7 * .)), "
     "sum($descending ! (let $x := position() + . return $x * $x - 3)), "
     "sum((3037000459 to 3037000590) ! (let $n := . return $n * $n + 1)), "
     "sum((1 to 90000) ! (let $n := . + 1 return $n * $n * $n)), "
     "sum((-90000 to 90000) ! (let $n := . + 0 return $n * $n * $n)))",
     "169977520 4146880 1217485128527352505018 16403593526325270000 0"},
    {"let $values := for $i in 1 to 70 return "
     "if ($i eq 33) then xs:integer('9223372036854775807') "
     "else if ($i eq 65) then xs:integer('-9223372036854775808') else $i, "
     "$added := $values ! (. + 1), $subtracted := $values ! (. - 1) "
     "return ($added[(32, 33, 34)], $subtracted[(64, 65, 66)])",
     "33 9223372036854775808 35 63 -9223372036854775809 65"},
    {"let $root := <root rate='-0E0'><value> +.50 </value>"
     "<multi>-<digit>2</digit>.25</multi><bad>x</bad></root> "
     "return (xs:decimal($root/value), $root/multi cast as xs:decimal, "
     "xs:float($root/@rate) eq 0, 1e0 div xs:double($root/@rate) lt 0e0, "
     "try { xs:decimal($root/bad) } catch * { local-name-from-QName($err:code) })",
     "0.5 -2.25 true() true() \"FORG0001\""},
    {"let $root := <root><n>+999999999999999999</n><n>-999999999999999999</n>"
     "<n> &#x9;+007 </n><n>-9223372036854775808</n><n>9223372036854775808</n>"
     "<n>12 3</n><n>+</n></root> "
     "return $root/n ! (try { xs:integer(.) } catch * { local-name-from-QName($err:code) })",
     "999999999999999999 -999999999999999999 7 -9223372036854775808 "
     "9223372036854775808 \"FORG0001\" \"FORG0001\""},
    {"let $root := <root>{for $i in 1 to 1200 return "
     "<row i='{$i}' value=\"{if ($i eq 7) then 'bad' else "
     "if ($i eq 8) then '-9223372036854775808' else '2'}\"/>}</root>, "
     "$rows := $root/row "
     "return for $pass in 1 to 5 return try { "
     "  sum($rows ! (let $i := xs:integer(@i) "
     "    return if ($i eq 7 and $pass lt 5) then 0 "
     "      else if (xs:integer(@value) lt 0) then 1 else $pass)) "
     "} catch * { local-name-from-QName($err:code) }",
     "1199 2397 3595 4793 \"FORG0001\""},
    {"declare function local:check($numbers as xs:double*) { "
     "  (count($numbers), 1e0 div $numbers[1] lt 0e0, "
     "   $numbers[2] eq xs:double('INF'), not($numbers[3] eq $numbers[3]), $numbers[4] eq 1.25e0) "
     "}; declare function local:total($numbers as xs:integer*) { sum($numbers) }; "
     "let $catalog := <catalog>{for $index in 1 to 160 return "
     "<row price=\"{switch($index) case 1 return ' -0e5 ' case 2 return '+INF' "
     "case 3 return 'NaN' default return '1.25'}\" units='{$index}' "
     "invalid=\"{if ($index eq 160) then 'bad' else '2'}\" "
     "wide=\"{if ($index eq 1) then '9223372036854775808' else '1'}\"/>}</catalog> "
     "return (local:check($catalog/row/@price), local:total($catalog/row/@units), "
     "deep-equal(local:check($catalog/row/@price), local:check($catalog/row/@price ! xs:double(.))), "
     "sum($catalog/row/@units ! xs:integer(.)), "
     "local:total($catalog/row/@wide), "
     "try { local:check($catalog/row/@invalid) } catch * { local-name-from-QName($err:code) }, "
     "try { sum($catalog/row/@invalid ! xs:double(.)) } catch * { local-name-from-QName($err:code) })",
     "160 true() true() true() true() 12880 true() 12880 9223372036854775967 \"FORG0001\" \"FORG0001\""},
    {"declare namespace p = 'urn:keys'; "
     "let $doc := document {<catalog>"
     "<row pad='x' p:key='one'/><row key='ignore'/>"
     "<row p:key='two' pad='y'/><row a='z' b='x' p:key='three'/>"
     "</catalog>}, $keys := $doc/catalog/row/@p:key "
     "return (count($keys), $keys ! string(.), $keys[2] is $doc/catalog/row[3]/@p:key)",
     "3 \"one\" \"two\" \"three\" true()"},
    {"declare namespace s = 'urn:typed-child'; "
     "declare function local:row($i as xs:integer) as element() { "
     "if ($i mod 2 eq 0) then <s:row n='{$i}'/> else <row n='{$i}'/> }; "
     "declare function local:wrong() as element(row) { <other/> }; "
     "let $root := <root>{'before', (for $i in 1 to 4 return local:row($i)), 'after', "
     "try { local:wrong() } catch * { <caught>{local-name-from-QName($err:code)}</caught> }}</root> "
     "return (string($root/text()[1]), $root/s:row/@n ! xs:integer(.), "
     "string($root/text()[2]), string($root/caught))",
     "\"before\" 2 4 \"after\" \"XPTY0004\""},
    {"let $long := string-join((1 to 90) ! 'x'), "
     "$node := element row {attribute id { ('p', $long, 'q') }, text { ('left', $long, 'right') }} "
     "return (string-length($node/@id), $node/@id = ('p ' || $long || ' q'), "
     "string-length($node), string($node) = ('left ' || $long || ' right'))",
     "94 true() 101 true()"},
    {"let $document := <root>"
     "<person id='same' n='self'><person id='same' n='1'/>"
     "<group><person id='same' n='2'/></group><other id='same' n='3'/>"
     "{for $i in 1 to 68 return <person id='unsought'/>}</person>"
     "<person id='same' n='self'><person id='same' n='4'/></person></root>, "
     "$probe := 'same' "
     "return for $i in 1 to 3 for $scope in $document/person "
     "return (string-join($scope/descendant::person[@id = $probe]/@n ! string(), ','), "
     "string-join($scope/child::person[@id = $probe]/@n ! string(), ','))",
     "\"1,2\" \"1\" \"4\" \"4\" \"1,2\" \"1\" \"4\" \"4\" \"1,2\" \"1\" \"4\" \"4\""},
    {"let $keys := (10.0, -1.2, 1.2, 0.0, -1.20, 0.001), "
     "$ascending := for $i in 1 to 72 stable order by $keys[($i - 1) mod 6 + 1] "
     "return $i, "
     "$descending := for $i in 1 to 72 stable order by $keys[($i - 1) mod 6 + 1] "
     "descending, $i mod 2 ascending return $i, "
     "$wide := (100000000000000000.2, -1.2, 1.2, 0.0, -1.20, 0.001), "
     "$fallback := for $i in 1 to 72 stable order by $wide[($i - 1) mod 6 + 1] "
     "descending, $i mod 2 ascending return $i, "
     "$sorted := sort(for $i in 1 to 72 return $keys[($i - 1) mod 6 + 1]) "
     "return ($ascending[1 to 5], $descending[1 to 3], $fallback[1 to 3], "
     "$sorted[(1, 25, 37, 49, 61)])",
     "2 5 8 11 14 1 7 13 1 7 13 -1.2 0 0.001 1.2 10"},
    {"let $prices := (12.33, -9.271, 4.5, 0.00), "
     "$column := for $i in 1 to 8 return $prices[1 + $i mod 4], "
     "$wide := for $i in 1 to 3 return (1000000000000000000000000.125, "
     "-1000000000000000000000000, 0.125)[$i] "
     "return (sum($column), avg($column), sum($column) instance of xs:decimal, sum($wide))",
     "15.118 1.88975 true() 0.25"},
    {"let $values := (1 to 100, 200 to 299) "
     "return ($values[position() > last() - 2], count($values[position() != last() idiv 2]), "
     "$values[2 * position() = last()], "
     "try { $values[position() > last() idiv 0] } catch err:FOAR0001 { 'zero' })",
     "298 299 199 100 \"zero\""},
    {"let $values := (1 to 4, 10 to 12, 20 to 23, 30 to 33, 40 to 43, 50 to 54, 60 to 63) "
     "return (subsequence($values, 4, 19), $values[position() ge 24], "
     "count(subsequence($values, 30)), ($values[position() le 1])[last()])",
     "4 10 11 12 20 21 22 23 30 31 32 33 40 41 42 43 50 51 52 54 60 61 62 63 0 1"},
    {"let $scale := 3, $shift := 1, "
     "$convert := fn($n as xs:integer) as xs:integer { $n * $scale + $shift } "
     "return ($convert(7), $convert(9223372036854775807))",
     "22 27670116110564327422"},
    {"let $array := array:join(([0, ()], array { 1 to 80 }, [[81]])), $map := map{'range': 1 to 90, 'other': ()} "
     "return (count($array?*), ($array?*)[2], ($array?*)[last()]?1, count($map?*), "
     "empty([]?*), exists($map?*), try { count((1)?*) } catch err:XPTY0004 { 'invalid' })",
     "82 1 81 90 true() true() \"invalid\""},
    {"let $tree := <rows>{for $i in 1 to 80 return <row i='{$i}'/>}</rows>, "
     "$rows := $tree/row, $left := $rows[position() le 64], $right := $rows[position() ge 32], "
     "$duplicates := for $i in 1 to 80 return $rows[2] "
     "return (count($left union $right), count($left intersect $right), count($left except $right), "
     "($left intersect $right)[1] is $rows[32], count($left except $left), count($left union ()), "
     "count($left intersect $rows[80]), count($left union <separate/>), "
     "($left intersect $rows[37]) is $rows[37], count($rows[37] except $left), "
     "count($duplicates), ($duplicates union ()) is $rows[2])",
     "80 33 31 true() 0 64 0 65 true() 0 80 true()"},
    {"let $items := fold-left(1 to 96, (), fn($out, $i) { ($out, [$i, $i + 1]) }), "
     "$joined := ([-1], $items), $slice := subsequence($joined, 32, 40) "
     "return (count($items), $items[32]?2, $items[33]?2, $items[last()]?2, "
     "$joined[1]?1, $joined[2]?1, count($slice), $slice[1]?1, $slice[last()]?1)",
     "96 33 34 97 -1 1 40 31 70"},
    {"let $stored := 1 to 10, $combined := (21 to 23, 31 to 34) "
     "return ($stored[last() - 2], $combined[last() + 1 - 1], $combined[last() idiv 2], "
     "count($combined[last() + 1]), count($combined[last() > 4]), "
     "count(()[last() idiv 0]), "
     "try { $stored[last() idiv 0] } catch err:FOAR0001 { 'divide by zero' })",
     "8 34 23 0 7 0 \"divide by zero\""},
    {"let $array := array { (1 to 100) ! (. * 2 + 1) }, "
     "$suffix := array:subarray($array, 98), "
     "$edited := array:put($array, 50, 'changed'), "
     "$joined := array:join(($array, [()], $array)) "
     "return (array:size($array), $array(100), array:items($suffix), "
     "count(array:flatten($array)), $edited(50), $edited(51), "
     "array:size($joined), count($joined(101)), $joined(102))",
     "100 201 197 199 201 100 \"changed\" 103 201 0 3"},
    {"let $first := array { 1 to 80 }, "
     "$second := fold-left(200 to 264, [], fn($array,$i) {array:append($array, ($i, $i + 1))}), "
     "$joined := array:join(([0], $first, [], [()], $second, [99])) "
     "return (array:size($joined), $joined(1), count($joined(82)), $joined(83), "
     "$joined(147), $joined(148), (array:split($second))[65]?1, array:size($second))",
     "148 0 0 200 201 264 265 99 264 265 65"},
    {"let $range := array { 1 to 80 }, "
     "$mixed := array:join(([0], array:subarray($range, 77), [[81, 82]], array:subarray($range, 1, 4), [99])) "
     "return (array:items($mixed), array:flatten($mixed))",
     "0 77 78 79 80 [81,82] 1 2 3 4 99 0 77 78 79 80 81 82 1 2 3 4 99"},
    {"let $map := map{'x': 1 to 200, 'y': 201 to 300}, $array := [1 to 200, (), 9] "
     "return (count($map?x), count($map?missing), count($map?('y', 'x')), "
     "sum($array?1), count($array?(xs:untypedAtomic('2'))), $array?3, "
     "try { $array?0 } catch err:FOAY0001 { 'bounds' })",
     "200 0 300 20100 0 9 \"bounds\""},
    {"let $saved := fold-left(1 to 64, [], fn($array, $i) { array:append($array, ($i, $i * 2)) }), "
     "$next := array:append($saved, ('end', 65)), "
     "$slice := array:subarray($next, 31, 5), "
     "$updated := array:put($next, 65, 700), "
     "$inserted := array:insert-before($next, 33, -1), "
     "$removed := array:remove($next, 32) "
     "return (array:size($saved), $saved(64), array:size($next), $next(65), "
     "$slice(3), $updated(65), $inserted(33), $inserted(34), $removed(32))",
     "64 64 128 65 \"end\" 65 33 66 700 -1 33 66 33 66"},
    {"let $values := (1 to 80) ! (switch (.) "
     "case 1 return xs:double('NaN') case 2 return 0e0 case 3 return xs:float('-0') "
     "case 4 return xs:double('-INF') case 5 return xs:double('INF') "
     "case 6 return xs:float('NaN') default return 1e0) "
     "let $sorted := sort($values) "
     "let $positions := for $position in 1 to 80 stable order by $values[$position] descending return $position "
     "return (is-NaN($sorted[1]), $sorted[1] instance of xs:double, $sorted[2] instance of xs:float, "
     "1e0 div xs:double($sorted[4]) eq xs:double('INF'), 1e0 div xs:double($sorted[5]) eq xs:double('-INF'), "
     "head($positions), $positions[2], subsequence($positions, 76))",
     "true() true() true() true() true() 5 7 2 3 4 1 6"},
    {"declare namespace p = 'urn:case'; "
     "declare function local:kind($value) { typeswitch ($value) "
     "case $match as element(p:b) | element(b) return string($match/@id) "
     "case element(b) return error() case element(c) return 'c' default return 'other' }; "
     "(local:kind(<b id='plain'/>), local:kind(<p:b id='qualified'/>), local:kind(<c/>), "
     "local:kind(<p:c/>), local:kind((<b/>, <c/>)), local:kind(()), local:kind(42), "
     "typeswitch (<b/>) case element() return 'any' case element(b) return error() default return error())",
     "\"plain\" \"qualified\" \"c\" \"other\" \"other\" \"other\" \"other\" \"any\""},
    {"let $source := <root><before/><part key='x'><first/>text<!--note--><?keep data?><last/></part><after/></root> "
     "let $copy := <out>{('prefix', $source/part, $source/part, 'suffix')}</out> "
     "let $namespaced := <out xmlns:p='urn:copy'>{$source/part}</out> "
     "return (deep-equal($copy/part[1], $source/part), $copy/part[1] is $source/part, "
     "$copy/part[1] is $copy/part[2], $copy/part[1]/following-sibling::part is $copy/part[2], "
     "$copy/part[2]/last/parent::part is $copy/part[2], count($copy/part/comment()), "
     "count($copy/part/processing-instruction('keep')), "
     "string-join($copy/text(), '-'), string(namespace-uri-for-prefix('p', $namespaced/part)))",
     "true() false() false() true() true() 2 2 \"prefix-suffix\" \"urn:copy\""},
    {"let $source := <a xmlns:p='urn:outer'><p:b><inner xmlns='urn:default'>"
     "<clear xmlns='' xmlns:p='urn:inner' p:code='x'/></inner></p:b></a> "
     "let $copy := <out xmlns:p='urn:target'>{$source/*}</out> "
     "let $clear := $copy/*/*/clear "
     "return (string(namespace-uri($copy/*)), string(namespace-uri($copy/*/*)), "
     "string(namespace-uri($clear)), string(namespace-uri-for-prefix('p', $clear)), "
     "string(namespace-uri($clear/@*)), deep-equal($source/*, $copy/*, map{'in-scope-namespaces': true()}))",
     "\"urn:outer\" \"urn:default\" \"\" \"urn:inner\" \"urn:inner\" true()"},
    /* 4.13.8: groups in the order of their first tuples; non-grouping
       variables become sequences, constants too. */
    {"for $x in (1, 2, 3, 4, 5) let $c := 7 group by $k := $x mod 2 "
     "return $k || ':' || string-join($x, ',') || ':' || count($c)",
     "\"1:1,3,5:3\" \"0:2,4:2\""},
    {"for $x in (1, 2, 3, 4) let $k := $x mod 2 group by $k order by $k return sum($x)",
     "6 4"},
    /* Keys are atomized; untyped atomics equal strings; empty keys form
       a group; NaN equals NaN; 1 and 1.0 are one key. */
    {"for $e in (<a>x</a>, 'x', <a>y</a>) group by $k := $e return count($e)", "2 1"},
    {"for $x in ([1], [], [2], []) group by $k := $x?* return count($x)", "1 2 1"},
    {"for $x in (xs:double('NaN'), 1, 1.0, xs:double('NaN')) group by $k := $x return count($x)",
     "2 2"},
    /* Dates and times without timezone have the implicit one (F&O 4.0,
       fn:deep-equal). */
    {"for $k in (xs:dateTime('2015-04-08T01:30:00'), adjust-dateTime-to-timezone("
     "xs:dateTime('2015-04-08T01:30:00'), implicit-timezone())) group by $g := $k "
     "return count($k)",
     "2"},
    /* Two keys, a collation. */
    {"for $p in ('a1', 'b2', 'A1', 'a2') group by $l := substring($p, 1, 1) "
     "collation 'http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive', "
     "$n := substring($p, 2) return string-join($p, '+')",
     "\"a1+A1\" \"b2\" \"a2\""},
    {"for $x in 1 to 3 group by $x return $x", "1 2 3"},
    {"for $x in () group by $x return $x", ""},
    /* order by over an empty tuple stream sorts nothing. */
    {"for $x in () order by $x return $x", ""},
    {"for $x in (1, 2) where $x > 2 order by $x descending return $x", ""},
    {"let $rows := (for $i in 1 to 129 stable order by $i mod 7 descending, $i mod 3 ascending "
     "return $i) return (subsequence($rows, 1, 8), subsequence($rows, 122))",
     "6 27 48 69 90 111 13 34 91 112 14 35 56 77 98 119"},
    {"let $tree := <rows>{for $i in 1 to 180 "
     "return <row n='{$i}' k='{$i mod 2}' s='{if ($i mod 3 eq 0) then \"z\" else \"a\"}'/>}</rows>, "
     "$sorted := for $row in $tree/row stable order by xs:integer($row/@k) descending, string($row/@s) "
     "return xs:integer($row/@n) "
     "return (subsequence($sorted, 1, 6), subsequence($sorted, 175))",
     "1 5 7 11 13 17 150 156 162 168 174 180"},
    {"let $tree := <rows>{for $i in 1 to 160 "
     "return <row n='{$i}' k='{if ($i eq 151) then \"invalid\" else $i}'/>}</rows> "
     "return try { for $row in $tree/row order by xs:integer($row/@k) return $row/@n } "
     "catch err:FORG0001 { 'bad key' }",
     "\"bad key\""},
    {"declare namespace p = 'urn:labels'; "
     "let $tree := <rows>{for $i in 1 to 160 "
     "return <row n='{$i}' label='other' p:label='β{$i}'/>}</rows>, "
     "$sorted := for $row in $tree/row order by xs:integer($row/@n) descending return $row, "
     "$labels := for $row in $sorted return string($row/@p:label) "
     "return (count($labels), $labels[1], $labels[33], $labels[last()], string(($sorted/@n)[1]))",
     "160 \"β160\" \"β128\" \"β1\" \"1\""},
    {"let $tree := <rows>{for $i in 1 to 160 "
     "return if ($i eq 159) then <row/> else <row label='{$i}'/>}</rows>, "
     "$labels := for $row in $tree/row return string($row/@label) "
     "return (count($labels), $labels[158], $labels[159], $labels[160])",
     "160 \"158\" \"\" \"160\""},
    {"for $x in ([2], [1]) order by $x(1) return $x(1)", "1 2"},
    {"for $x allowing empty in () order by $x return (exists($x), 'row')", "false() \"row\""},
    {"for $x in (3, 1, 2) let $label := 'row' order by $x count $n return $label || $n || $x",
     "\"row11\" \"row22\" \"row33\""},
    {"declare function local:pass($row as element(r)) as element(r) { $row }; "
     "declare function local:labels($rows as element(r)*) as xs:string* { "
     "for $row in $rows return string(local:pass($row)/@label) }; "
     "declare function local:optional($rows as element(r)*) { "
     "for $row allowing empty in $rows return local:pass($row) }; "
     "(local:labels((<r label='a'/>, <r label='b'/>)), "
     "try { local:labels(<other/>) } catch err:XPTY0004 { 'wrong element' }, "
     "try { local:optional(()) } catch err:XPTY0004 { 'empty row' })",
     "\"a\" \"b\" \"wrong element\" \"empty row\""},
    {"declare function local:scale($row as element(r), $factor as xs:integer) as xs:integer { "
     "xs:integer($row/@n) * $factor }; "
     "(local:scale(<r n='42'/>, 2), local:scale(<r n='9223372036854775807'/>, 2), "
     "try { local:scale(<r n='bad'/>, 2) } catch err:FORG0001 { 'invalid' })",
     "84 18446744073709551614 \"invalid\""},
    {"let $catalog := <catalog>{for $i in 1 to 160 return "
     "if ($i mod 2 eq 0) then <row b='{$i mod 5}' a='{$i}'/> else <row a='{$i}' b='{$i mod 5}'/>}</catalog>, "
     "$rows := $catalog/row, "
     "$values := for $row in $rows return xs:integer($row/@a) + 2 * xs:integer($row/@b), "
     "$selected := $rows[xs:integer(@a) + 2 * xs:integer(@b) gt 159] "
     "return (count($values), sum($values), count($selected), "
     "$selected[1] is $rows[154], $selected[last()] is $rows[160], "
     "every $row in $rows satisfies xs:integer($row/@a) + 2 * xs:integer($row/@b) lt 180)",
     "160 13520 5 true() true() true()"},
    {"let $catalog := <catalog>{for $i in 1 to 160 "
     "return <row n='{if ($i eq 2) then \"bad\" else $i}'/>}</catalog>, $rows := $catalog/row "
     "return (some $row in $rows satisfies xs:integer($row/@n) eq 1, "
     "try { sum(for $row in $rows return xs:integer($row/@n)) } catch err:FORG0001 { 'invalid' })",
     "true() \"invalid\""},
    {"let $catalog := <catalog>{for $i in 1 to 160 "
     "let $odd := $i mod 2 return <row kind='{$odd}' "
     "a='{if ($odd gt 0) then $i else \"invalid\"}' b='{if ($odd gt 0) then \"invalid\" else $i}'/>}"
     "</catalog>, $rows := $catalog/row, "
     "$values := for $row in $rows return "
     "if (xs:integer($row/@kind) gt 0) then xs:integer($row/@a) else -xs:integer($row/@b) "
     "return (sum($values), $rows[xs:integer(@kind) gt 0 and xs:integer(@a) ge 157]/@a ! string(.), "
     "every $row in $rows satisfies if (xs:integer($row/@kind) gt 0) "
     "then xs:integer($row/@a) gt 0 else xs:integer($row/@b) gt 0)",
     "-80 \"157\" \"159\" true()"},
    {"declare function local:scale($x as xs:integer, $rate as xs:integer) as xs:integer { "
     "if ($x lt 0) then $x + 10 else $x * $rate + 1 }; "
     "declare function local:score($x as xs:integer, $rate as xs:integer) as xs:integer { "
     "local:scale($x, $rate) + 1 }; "
     "declare function local:above($x as xs:integer, $minimum as xs:integer) as xs:boolean { "
     "$x gt $minimum }; "
     "declare function local:report($rows, $rate as xs:integer, $minimum as xs:integer) { "
     "let $scores := for $row in $rows return local:score(xs:integer($row/@n), $rate), "
     "$selected := $rows[local:above(local:score(xs:integer(@n), $rate), $minimum)] "
     "return (sum($scores), count($selected), $selected/@n ! xs:integer(.)) }; "
     "let $tree := <nodes>{for $i in -90 to 89 return <row n='{$i}'/>}</nodes> "
     "return local:report($tree/row, 2, 177)",
     "5085 2 88 89"},
    {"let $rows := for $i in 1 to 24 return <row k='{$i mod 4}' n='{$i}'/> "
     "return for $probe in ('2', '1', '9') "
     "for $row in $rows where $row/@k = $probe return xs:integer($row/@n)",
     "2 6 10 14 18 22 1 5 9 13 17 21"},
    {"let $rows := for $i in 1 to 24 return <row k='{$i mod 4}' n='{$i}'/> "
     "return for $probe in ('2', '1', '9') "
     "for $row in $rows let $key := $row/@k where $key = $probe "
     "return (fn() { string($key) })() || ':' || $row/@n",
     "\"2:2\" \"2:6\" \"2:10\" \"2:14\" \"2:18\" \"2:22\" "
     "\"1:1\" \"1:5\" \"1:9\" \"1:13\" \"1:17\" \"1:21\""},
    {"declare function local:rows($tree) { $tree/site/row }; "
     "let $tree := document { <site>{for $i in 1 to 2050 return <row id='{$i}'/>}</site> }, "
     "$other := document { <site><row/><row/></site> } "
     "return for $doc in ($tree, $other, $tree) "
     "let $rows := local:rows($doc) "
     "return (count($rows), count($rows/@id), count(subsequence($rows, 2)/@id), "
     "local:rows($doc)[last()] is $rows[last()])",
     "2050 2050 2049 true() 2 0 0 true() 2050 2050 2049 true()"},
    {"declare function local:members($d as node()) as element()* { $d/root/member }; "
     "declare function local:keys($d) as attribute()* { $d/root/member/@key }; "
     "let $d := document { <root><member key='a'/><member/></root> }, "
     "$blank := document { <root/> } "
     "return (count(local:members($d)), exists(local:keys($d)), empty(local:members($blank)), "
     "empty(local:members($d)), exists(local:keys($blank)))",
     "2 true() true() false() false()"},
    {"declare function local:front($g as node()) as element(item)* { local:middle($g) }; "
     "declare function local:middle($g as node()) as element()* { local:items($g) }; "
     "declare function local:items($g as node()) as element(item)* { $g/item }; "
     "let $g := <group><item/><other/><item/></group>, $blank := <group/>, $nodes := local:front($g) "
     "return (count(local:front($g)), exists(local:front($g)), empty(local:front($blank)), "
     "$nodes[1] is $g/item[1], $nodes[2] is $g/item[2])",
     "2 true() true() true() true()"},
    {"declare function local:front($g as node()) as empty-sequence() { local:items($g) }; "
     "declare function local:items($g as node()) as element()* { $g/item }; "
     "exists(local:front(<group><item/></group>))",
     "error:XPTY0004"},
    {"declare function local:front($g as node()) as element()* { local:items($g) }; "
     "declare function local:items($g as element(group)) as element()* { $g/item }; "
     "count(local:front(<wrong><item/></wrong>))",
     "error:XPTY0004"},
    {"declare function local:strict($d as node()) as element() { $d/root/member }; "
     "exists(local:strict(document { <root><member/><member/></root> }))",
     "error:XPTY0004"},
    {"declare function local:members($d as node()) as element()* { $d/root/member }; "
     "count(local:members(1))",
     "error:XPTY0004"},
    {"declare function local:rows($nodes as element(row)*) as element(row)* { $nodes }; "
     "declare function local:carry($row, $map, $array, $number) { "
     "if ($number gt 0) then ($row, $map?answer, $array?1) else () }; "
     "let $root := <root><row/><other/><row/></root>, $rows := local:rows($root/row), "
     "$out := local:carry($rows[1], map { 'answer': 7 }, [8], count($rows)) "
     "return ($out[1] is $rows[1], $out[2], $out[3], "
     "try { count(local:rows($root/*)) } catch err:XPTY0004 { 99 })",
     "true() 7 8 99"},
    {"declare function local:key($row as element()) { $row/@id }; "
     "declare function local:id($row) { local:key($row) }; "
     "declare function local:buyer($row) { $row/buyer/@person }; "
     "let $d := <site><people><person id='p1'/><person id='p2'/></people><auctions>"
     "<auction><buyer person='p1'/></auction><auction><buyer person='p2'/><buyer person='p1'/></auction>"
     "</auctions></site>, $a := $d/auctions/auction "
     "return string-join(for $p in $d/people/person let $m := $a[local:buyer(.) = local:id($p)] "
     "return concat(local:id($p), '|', count($m)), ',')",
     "\"p1|2,p2|1\""},
    {"declare function local:id($row as element(other)) { $row/@id }; "
     "let $d := <site><people><person id='p1'/></people></site> "
     "return string-join(for $p in $d/people/person return concat(local:id($p), '|'), ',')",
     "error:XPTY0004"},
    {"declare function local:buyer($row as element()) { $row/buyer/@person }; "
     "let $d := <site><people><person id='p1'/></people><auctions id='a1'/></site>, $a := $d/auctions/@id "
     "return string-join(for $p in $d/people/person let $m := $a[local:buyer(.) = $p/@id] "
     "return concat($p/@id, '|', count($m)), ',')",
     "error:XPTY0004"},
    /* A grouping key of two items is XPTY0004. */
    {"for $x in 1 to 2 group by $k := (1, 2) return $k", "error:XPTY0004"},
    {"for $x in 1 to 2 group by $k as xs:string := $x return $k", "error:XPTY0004"},
    /* 4.13.4.1: tumbling windows. */
    {"for tumbling window $w in (2, 4, 6, 8, 10, 12, 14) start at $s only end at $e "
     "when $e - $s eq 2 return string-join($w, ' ')",
     "\"2 4 6\" \"8 10 12\""},
    {"for tumbling window $w in (2, 4, 6, 8, 10, 12, 14) start at $s end at $e "
     "when $e - $s eq 2 return string-join($w, ' ')",
     "\"2 4 6\" \"8 10 12\" \"14\""},
    {"for tumbling window $w in (2, 4, 6, 8, 10, 12, 14) start at $s when $s mod 3 = 1 "
     "return string-join($w, ' ')",
     "\"2 4 6\" \"8 10 12\" \"14\""},
    {"for tumbling window $w in (2, 4, 6, 8, 10, 12, 14) end $last when $last mod 3 = 0 "
     "return string-join($w, ' ')",
     "\"2 4 6\" \"8 10 12\" \"14\""},
    {"for tumbling window $w in (2, 4, 6, 8, 10, 12, 14) start $first at $s "
     "only end $last at $e when $e - $s eq 2 return [$first, $last]",
     "[2,6] [8,12]"},
    /* 4.13.4.2: sliding windows. */
    {"for sliding window $w in (2, 4, 6, 8, 10, 12, 14) start at $s only end at $e "
     "when $e - $s eq 2 return avg($w)",
     "4 6 8 10 12"},
    {"for sliding window $w in (2, 4, 6, 8, 10, 12, 14) start at $s end at $e "
     "when $e - $s eq 2 return count($w)",
     "3 3 3 3 3 2 1"},
    /* All nine variables; previous and next are empty at the ends. */
    {"for tumbling window $w in (1, 2, 3) start $s at $sp previous $spr next $sn when true() "
     "end $e at $ep previous $epr next $en when true() "
     "return [$w, $s, $sp, $spr, $sn, $e, $ep, $epr, $en]",
     "[1,1,1,(),2,1,1,(),2] [2,2,2,1,3,2,2,1,3] [3,3,3,2,(),3,3,2,()]"},
    /* Conditions read variables of earlier clauses and the focus. */
    {"for $n in (2, 3) for tumbling window $w in 1 to 6 start $s when $s mod $n = 1 "
     "return count($w)",
     "2 2 2 3 3"},
    {"<a n='2'/>/(for tumbling window $w in 1 to 4 start $s when $s mod @n = 1 return sum($w))",
     "3 7"},
    /* Window variables after the clause, with count and order by. */
    {"for tumbling window $w as xs:integer+ in 1 to 5 start $s when $s mod 2 = 1 count $c "
     "order by $s descending return $c",
     "3 2 1"},
    {"for tumbling window $w as xs:string+ in 1 to 2 start when true() return $w",
     "error:XPTY0004"},
    {"for tumbling window $w in (1, 2) start $s when ($s, $s) return $w", "error:FORG0006"},
    {"for sliding window $w in () start when true() end when true() return $w", ""},
};

static void test_queries_give_values(sxml_test_state *state) {
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(value_cases); case_index += 1) {
        static fixture test_fixture;
        static query_outcome outcome;
        SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
        const value_case *test_case = &value_cases[case_index];
        evaluate_query(&test_fixture, test_case->query, &outcome);
        const bool matches =
            (outcome.status == SXML_STATUS_OK || sxml_status_has_error_record(outcome.status)) &&
            strcmp(outcome.text, test_case->expected) == 0;
        if (!matches) {
            (void)fprintf(stderr, "query %s\nstatus %d, got %s\nexpected %s\n", test_case->query,
                          (int)outcome.status, outcome.text, test_case->expected);
        }
        SXML_TEST_EXPECT(state, matches);
        SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
        fixture_destroy(&test_fixture);
    }
}

static void test_large_stored_array(sxml_test_state *state) {
    static fixture test_fixture;
    static query_outcome outcome;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    evaluate_query(&test_fixture,
        "let $array := array { 1 to 1000000000 }, "
        "$joined := array:join(($array, [0], $array)), "
        "$items := array:items($joined), "
        "$flattened := array:flatten(([-1], [$joined, [-2]])) "
        "return (count(array:flatten($array)), array:items(array:subarray($array, 999999999)), "
        "count(array:items($joined)), $items[1000000001], $items[2000000001], "
        "count($flattened), $flattened[1000000002], $flattened[2000000003], "
        "count($joined?*), ($joined?*)[1000000001])", &outcome);
    SXML_TEST_EXPECT(state, outcome.status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strcmp(outcome.text,
        "1000000000 999999999 1000000000 2000000001 0 1000000000 2000000003 0 -2 2000000001 0") == 0);
    SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
    fixture_destroy(&test_fixture);
}

static void test_large_stored_concatenation(sxml_test_state *state) {
    static fixture test_fixture;
    static query_outcome outcome;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    evaluate_query(&test_fixture,
        "let $values := (1 to 1000000000, -1000000000 to -1), "
        "$crossing := subsequence($values, 1000000000, 1000000001), "
        "$negative := $values[position() gt 1000000000] "
        "return (count($crossing), $crossing[1], $crossing[2], $crossing[last()], "
        "count($negative), $negative[1], $negative[last()])", &outcome);
    SXML_TEST_EXPECT(state, outcome.status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strcmp(outcome.text,
        "1000000001 1000000000 -1000000000 -1 1000000000 -1000000000 -1") == 0);
    SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
    fixture_destroy(&test_fixture);
}

/* ------------------------------------------------------ Static errors */

typedef struct error_case {
    const char *query;
    const char *code;
} error_case;

static const error_case error_cases[] = {
    {"let $y := 1 return for $x in 1 to 3 group by $y return $y", "XQST0094"},
    {"for $x in 1 to 3 group by $x collation 'urn:unknown' return $x", "XQST0076"},
    {"for tumbling window $w in 1 to 3 start $w when true() return $w", "XQST0103"},
    {"for sliding window $w in 1 to 3 start $s when true() end $s when true() return $w",
     "XQST0103"},
    {"for tumbling window $w in 1 to 3 start $s when $w return $s", "XPST0008"},
    {"for tumbling window $w in 1 to 3 start $s when true() return $e", "XPST0008"},
};

static void test_static_errors_have_codes(sxml_test_state *state) {
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(error_cases); case_index += 1) {
        static fixture test_fixture;
        static query_outcome outcome;
        SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
        const error_case *test_case = &error_cases[case_index];
        outcome.status = compile_query(&test_fixture, test_case->query, &outcome);
        sxml_ir_unit_release(outcome.unit);
        const sxml_byte_view code = outcome.error_record.code.local_name;
        const bool matches = outcome.status == SXML_STATUS_STATIC_ERROR &&
                             code.byte_count == strlen(test_case->code) &&
                             memcmp(code.bytes, test_case->code, code.byte_count) == 0;
        if (!matches) {
            (void)fprintf(stderr, "query %s: status %d code %.*s\n", test_case->query,
                          (int)outcome.status, (int)code.byte_count, (const char *)code.bytes);
        }
        SXML_TEST_EXPECT(state, matches);
        SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
        fixture_destroy(&test_fixture);
    }
}

static void test_path_summaries_and_demands(sxml_test_state *state) {
    static fixture test_fixture;
    static query_outcome outcome;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    SXML_TEST_REQUIRE(state, compile_query(&test_fixture,
        "declare function local:front($g as node()) as element(item)* { local:middle($g) }; "
        "declare function local:middle($g as node()) as element()* { local:items($g) }; "
        "declare function local:items($g as node()) as element(item)* { $g/entries/item }; "
        "let $g := /group return (count(local:front($g)), exists(local:front($g)), local:front($g))",
        &outcome) == SXML_STATUS_OK);
    const sxml_ir_unit *unit = outcome.unit;
    bool summaries[4] = {false};
    for (uint32_t number = 1; number < unit->function_count; ++number) {
        const sxml_forward_path *summary = unit->functions[number].path_summary;
        if (summary != NULL && summary->helper_depth < SXML_TEST_COUNT(summaries)) {
            summaries[summary->helper_depth] = summary->count == 2;
        }
    }
    bool demands[3] = {false};
    for (uint32_t number = 1; number < unit->expression_count; ++number) {
        const sxml_forward_path *plan = unit->expressions[number].forward_path;
        if (plan != NULL && plan->helper_depth == 3 && plan->reduction < SXML_TEST_COUNT(demands)) {
            demands[plan->reduction] = true;
        }
    }
    SXML_TEST_EXPECT(state, summaries[1] && summaries[2] && summaries[3]);
    SXML_TEST_EXPECT(state, demands[SXML_PATH_REDUCTION_NONE] && demands[SXML_PATH_REDUCTION_COUNT] &&
                            demands[SXML_PATH_REDUCTION_EXISTS]);
    sxml_ir_unit_release(outcome.unit);
    SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
    fixture_destroy(&test_fixture);
}

static void test_integer_sum_through_row_helpers(sxml_test_state *state) {
    static fixture test_fixture;
    static query_outcome outcome;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    evaluate_query(&test_fixture,
        "declare function local:read($row as element()) as xs:integer { xs:integer($row/@n) }; "
        "declare function local:adjust($n as xs:integer) as xs:integer { $n * 3 + 7 }; "
        "declare function local:score($row as element()) as xs:integer { local:adjust(local:read($row)) }; "
        "declare function local:total($rows as node()*) { sum($rows ! local:score(.)) }; "
        "for $case in ('good', 'wide-total', 'wide-row', 'bad', 'missing', 'wrong-kind') "
        "let $root := <root>{for $i in 1 to 160 return "
        "if ($i ne 160) then <row n='{$i}'/> else switch ($case) "
        "case 'wide-total' return <row n='3074457345618258598'/> "
        "case 'wide-row' return <row n='9223372036854775808'/> "
        "case 'bad' return <row n='oops'/> "
        "case 'missing' return <row/> "
        "default return <row n='{$i}'/>}</root> "
        "return try { local:total(if ($case = 'wrong-kind') then $root/row/@n else $root/row) } "
        "catch * { local-name-from-QName($err:code) }",
        &outcome);
    SXML_TEST_EXPECT(state, outcome.status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strcmp(outcome.text,
        "39760 9223372036854815074 27670116110564366704 \"FORG0001\" \"XPTY0004\" \"XPTY0004\"") == 0);
    SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
    fixture_destroy(&test_fixture);
}

static void test_register_join_counts(sxml_test_state *state) {
    static const value_case cases[] = {
        {"declare function local:buyer($a as element()) { $a/buyer/@person }; "
         "declare function local:id($p as element()) { $p/@id }; "
         "let $site := document { <site><people><person id='p'/><person id=''/><person/></people> "
         "<closed_auctions>{for $i in 1 to 48 return "
         "<closed_auction><buyer person='p'/><buyer person='p'/><buyer person=''/><buyer/>"
         "</closed_auction>}</closed_auctions></site> }, "
         "$auctions := $site/site/closed_auctions/closed_auction "
         "return sum(for $p in $site/site/people/person "
         "return count($auctions[local:buyer(.) = local:id($p)]))", "96"},
        {"declare function local:buyer($a as element()) { $a/buyer/@person }; "
         "declare function local:id($p as element()) { $p/@id }; "
         "let $site := document { <site><people><person/></people> "
         "<closed_auctions>{for $i in 1 to 48 return "
         "<closed_auction><buyer person='p'/></closed_auction>}</closed_auctions></site> }, "
         "$auctions := $site/site/closed_auctions/closed_auction/buyer/@person "
         "return sum(for $p in $site/site/people/person "
         "return count($auctions[local:buyer(.) = local:id($p)]))", "error:XPTY0004"},
    };
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(cases); ++case_index) {
        static fixture test_fixture;
        static query_outcome outcome;
        SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
        evaluate_query(&test_fixture, cases[case_index].query, &outcome);
        SXML_TEST_EXPECT(state, strcmp(outcome.text, cases[case_index].expected) == 0);
        SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
        fixture_destroy(&test_fixture);
    }
}

static void test_register_path_cursor(sxml_test_state *state) {
    static const char query[] =
        "let $root := <root><row n='1'/><row n='2'/><row n='3'/></root> "
        "return $root ! ("
        "  head(for-each(child::row, function($r) { if ($r/@n = '1') then $r else error() })) is child::row[1], "
        "  count(take-while(child::missing, function($r) { error() })), "
        "  count(take-while(child::row, function($r) { $r/@n = '1' })))";
    static fixture test_fixture;
    static query_outcome outcome;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    SXML_TEST_REQUIRE(state, compile_query(&test_fixture, query, &outcome) == SXML_STATUS_OK);
    bool deferred_axis = false;
    for (uint32_t expression_index = 1; expression_index < outcome.unit->expression_count; ++expression_index) {
        const sxml_ir_expression *expression = &outcome.unit->expressions[expression_index];
        if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_LET && expression->let.is_deferred) {
            const sxml_ir_expression *producer =
                sxml_ir_unit_get_expression(outcome.unit, expression->let.bound_expression);
            deferred_axis |= producer->expression_kind == SXML_IR_EXPRESSION_KIND_STEP &&
                             producer->step.axis == SXML_AXIS_CHILD;
        }
    }
    SXML_TEST_EXPECT(state, deferred_axis);
    sxml_ir_unit_release(outcome.unit);
    evaluate_query(&test_fixture, query, &outcome);
    SXML_TEST_EXPECT(state, outcome.status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strcmp(outcome.text, "true() 0 1") == 0);
    SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
    fixture_destroy(&test_fixture);
}

static void test_attribute_string_membership(sxml_test_state *state) {
    static fixture test_fixture;
    static query_outcome outcome;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    evaluate_query(&test_fixture,
        "declare function local:find($root as element(), $keys as xs:anyAtomicType*) { "
        "  $root/r[@id = $keys]/@pos ! xs:integer(.) "
        "}; "
        "let $root := <root><r id='x' pos='1'/><r pos='2'/><r id='' pos='3'/>"
        "<r id='x' pos='4'/><r id='01' pos='5'/><r id='X' pos='6'/></root> "
        "return (local:find($root, ('', 'x', 'x')), "
        "local:find(<root><r id='01' pos='5'/><r id='2' pos='6'/></root>, (1, '2')))",
        &outcome);
    SXML_TEST_EXPECT(state, outcome.status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strcmp(outcome.text, "1 3 4 5 6") == 0);
    SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
    fixture_destroy(&test_fixture);
}

static void test_child_scan_reports(sxml_test_state *state) {
    static fixture test_fixture;
    static query_outcome outcome;
    SXML_TEST_REQUIRE(state, fixture_create(0, &test_fixture) == SXML_STATUS_OK);
    evaluate_query(&test_fixture,
        "let $doc := document { <root>pad<a/><b/><a/><way>"
        "<tag k='pick' v='x'/><tag k='pick'/><tag v='other'/>"
        "<tag k='pick' v='x'/><tag k='skip' v='y'/></way></root> }, "
        "$root := $doc/root "
        "return (string-join(('a=' || count($root/a), 'b=' || count($root/b), "
        "'z=' || count($root/z), 'again=' || count($root/a)), '|'), "
        "string-join(for $tag in $doc/root/way/tag[@k = 'pick'] "
        "group by $key := string($tag/@v) order by $key "
        "return $key || '=' || count($tag), '|'))",
        &outcome);
    SXML_TEST_EXPECT(state, outcome.status == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, strcmp(outcome.text, "\"a=2|b=1|z=0|again=2\" \"=1|x=2\"") == 0);
    SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
    fixture_destroy(&test_fixture);
}

/* -------------------------------------------------- Allocation failure */

/* Each value case again, failing each allocation in turn until one run
   succeeds: every failure is OUT_OF_MEMORY (or an error the evaluator
   raises for it) and releases everything. */
static void test_queries_survive_every_allocation_failure(sxml_test_state *state) {
    for (size_t case_index = 0; case_index < SXML_TEST_COUNT(value_cases); case_index += 1) {
        const value_case *test_case = &value_cases[case_index];
        uint64_t failing_allocation_number = 1;
        for (;;) {
            static fixture test_fixture;
            static query_outcome outcome;
            SXML_TEST_REQUIRE(state, fixture_create(failing_allocation_number, &test_fixture) ==
                                         SXML_STATUS_OK);
            evaluate_query(&test_fixture, test_case->query, &outcome);
            SXML_TEST_EXPECT(state, fixture_released_everything(&test_fixture));
            fixture_destroy(&test_fixture);
            if (strcmp(outcome.text, test_case->expected) == 0) {
                break;
            }
            const bool is_out_of_memory = outcome.status == SXML_STATUS_OUT_OF_MEMORY;
            SXML_TEST_EXPECT(state, is_out_of_memory);
            if (!is_out_of_memory) {
                (void)fprintf(stderr, "query %s allocation %llu: status %d %s\n", test_case->query,
                              (unsigned long long)failing_allocation_number, (int)outcome.status,
                              outcome.text);
                break;
            }
            failing_allocation_number += 1;
            SXML_TEST_REQUIRE(state, failing_allocation_number < 20000);
        }
    }
}

static const sxml_test_case xquery_flwor_test_cases[] = {
    {.name = "queries_match_golden_text", .function = test_queries_match_golden_text},
    {.name = "queries_give_values", .function = test_queries_give_values},
    {.name = "child_scan_reports", .function = test_child_scan_reports},
    {.name = "attribute_string_membership", .function = test_attribute_string_membership},
    {.name = "register_path_cursor", .function = test_register_path_cursor},
    {.name = "register_join_counts", .function = test_register_join_counts},
    {.name = "integer_sum_through_row_helpers", .function = test_integer_sum_through_row_helpers},
    {.name = "path_summaries_and_demands", .function = test_path_summaries_and_demands},
    {.name = "large_stored_array", .function = test_large_stored_array},
    {.name = "large_stored_concatenation", .function = test_large_stored_concatenation},
    {.name = "static_errors_have_codes", .function = test_static_errors_have_codes},
    {.name = "queries_survive_every_allocation_failure",
     .function = test_queries_survive_every_allocation_failure},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){
            .name = "xquery_flwor",
            .cases = xquery_flwor_test_cases,
            .case_count = SXML_TEST_COUNT(xquery_flwor_test_cases),
        },
        (sxml_test_command_line){
            .argument_count = argument_count,
            .arguments = arguments,
        });
}
