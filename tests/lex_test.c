/*
 * Tests for the lex:* extension module in urn:sxml:lex (src/lex.c,
 * src/function_library_lex.c; D339): feature registration, regex engine
 * constructs & UTF-8, bol rules, multi-mode goto/push/pop, tokenize
 * (records & xml, positions, start, stop-kind), next, scan-until (zero-copy
 * contiguous fast path, emit/skip splicing, trigger maps across map
 * varieties, collect: false()), all 5 error codes, end-to-end XQuery C
 * preprocessor, and OOM allocation-failure sweep.
 */
#include "lex_internal.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/xdm.h"
#include "sxml/xquery.h"
#include "test_runner.h"

#include <string.h>

#define TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)
#define PROLOG "declare namespace lex = 'urn:sxml:lex'; "

typedef struct lex_fixture {
    sxml_counting_allocator *counting_allocator;
    sxml_processor *processor;
    sxml_output_buffer *output_buffer;
} lex_fixture;

typedef struct fixture_options {
    bool enables_feature;
} fixture_options;

static sxml_allocator fixture_allocator(const lex_fixture *fixture) {
    return sxml_counting_allocator_as_allocator(fixture->counting_allocator);
}

static sxml_status fixture_create(const fixture_options *options,
                                  lex_fixture *fixture) {
    *fixture = (lex_fixture){0};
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
    const sxml_optional_feature feature = sxml_lex_feature();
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

static bool fixture_destroy(lex_fixture *fixture) {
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

static sxml_status run_query(const lex_fixture *fixture, const char *query_text,
                             sxml_error_record *error_record) {
    memset(error_record, 0, sizeof(*error_record));
    sxml_output_buffer_clear(fixture->output_buffer);
    sxml_xquery_query *query = NULL;
    sxml_status status = sxml_xquery_query_create(
        fixture_allocator(fixture),
        &(sxml_xquery_query_configuration){
            .processor = fixture->processor,
            .expression_text = text_of(query_text),
            .source_name = TEXT("lex_test.xq"),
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
            .serialization_method = SXML_SERIALIZATION_METHOD_TEXT};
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

static bool expect_output(const lex_fixture *fixture,
                          query_expectation expectation) {
    sxml_error_record error_record = {0};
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
    const char *expected_namespace;
    const char *expected_local_name;
} error_expectation;

static bool expect_error(const lex_fixture *fixture,
                         error_expectation expectation) {
    sxml_error_record error_record = {0};
    const sxml_status status =
        run_query(fixture, expectation.query_text, &error_record);
    return status != SXML_STATUS_OK &&
           sxml_byte_view_equals(error_record.code.namespace_uri,
                                 text_of(expectation.expected_namespace)) &&
           sxml_byte_view_equals(error_record.code.local_name,
                                 text_of(expectation.expected_local_name));
}

/* --------------------------------------------------------------- Cases */

static void test_feature_registration_and_absence(sxml_test_state *state) {
    SXML_TEST_EXPECT(
        state, sxml_byte_view_equals(
                   sxml_optional_feature_get_name(sxml_lex_feature()),
                   TEXT("lex")));
    const sxml_optional_feature_view all_features =
        sxml_all_optional_features();
    bool is_listed = false;
    for (size_t feature_index = 0;
         feature_index < all_features.optional_feature_count;
         feature_index += 1U) {
        if (all_features.optional_features[feature_index].definition ==
            sxml_lex_feature().definition) {
            is_listed = true;
        }
    }
    SXML_TEST_EXPECT(state, is_listed);

    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = false},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_error(
            &fixture,
            (error_expectation){
                .query_text = PROLOG "lex:compile({ 'rules': [] })",
                .expected_namespace = "http://www.w3.org/2005/xqt-errors",
                .expected_local_name = "XPST0017"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_single_mode_tokenize_maximal_munch(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'ws', 'pattern': '[ \\t\\r\\n]+', 'skip': true() }, "
                    "    { 'kind': 'comment', 'pattern': '/\\*[^*]*\\*+(?:[^/*][^*]*\\*+)*/', 'emit': ' ' }, "
                    "    { 'kind': 'kw', 'pattern': 'return|if' }, "
                    "    { 'kind': 'ident', 'pattern': '[A-Za-z_][A-Za-z0-9_]*' }, "
                    "    { 'kind': 'num', 'pattern': '[0-9]+' }, "
                    "    { 'kind': 'eq', 'pattern': '==' }, "
                    "    { 'kind': 'assign', 'pattern': '=' } "
                    "  ] "
                    "}) "
                    "return string-join("
                    "  $lexer?tokenize('if return1 == return/*c*/= 42') ! (?kind || ':' || ?value), "
                    "  '|')",
                .expected_output =
                    "kw:if|ident:return1|eq:==|kw:return|comment: |assign:=|num:42"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_regex_constructs_and_utf8(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'ws', 'pattern': '\\s+', 'skip': true() }, "
                    "    { 'kind': 'hex', 'pattern': '0x[0-9a-fA-F]{2,4}' }, "
                    "    { 'kind': 'exact', 'pattern': 'a{3}' }, "
                    "    { 'kind': 'atleast', 'pattern': 'b{2,}' }, "
                    "    { 'kind': 'esc', 'pattern': '\\x41\\u03BB' }, "
                    "    { 'kind': 'bracket', 'pattern': '[]a-]' }, "
                    "    { 'kind': 'utf8', 'pattern': '[\\u00E9\\u4E2D\\u03B1-\\u03C9]+' }, "
                    "    { 'kind': 'emoji', 'pattern': '\xF0\x9F\x9A\x80+' }, "
                    "    { 'kind': 'word', 'pattern': '\\w+' }, "
                    "    { 'kind': 'any', 'pattern': '.' } "
                    "  ] "
                    "}) "
                    "return string-join("
                    "  $lexer?tokenize('0x1aF aaa bbbb A\xCE\xBB ] - \xC3\xA9\xE4\xB8\xAD\xCE\xB1\xCF\x89 \xF0\x9F\x9A\x80\xF0\x9F\x9A\x80 z9') ! (?kind || '=' || ?value), "
                    "  ',')",
                .expected_output =
                    "hex=0x1aF,exact=aaa,atleast=bbbb,esc=A\xCE\xBB,bracket=],bracket=-,utf8=\xC3\xA9\xE4\xB8\xAD\xCE\xB1\xCF\x89,emoji=\xF0\x9F\x9A\x80\xF0\x9F\x9A\x80,word=z9"}));
    /* Dot excludes \n and \r. */
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'line', 'pattern': '.+' }, "
                    "    { 'kind': 'nl', 'pattern': '\\r?\\n' } "
                    "  ] "
                    "}) "
                    "return string-join("
                    "  $lexer?tokenize('alpha&#13;&#10;beta&#10;gamma') ! ?kind, ',')",
                .expected_output = "line,nl,line,nl,line"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_bol_rules(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'directive', 'pattern': '[ \\t]*#[A-Za-z]+', 'bol': true() }, "
                    "    { 'kind': 'hash', 'pattern': '#' }, "
                    "    { 'kind': 'nl', 'pattern': '\\r?\\n', 'emit': 'NL' }, "
                    "    { 'kind': 'ws', 'pattern': '[ \\t]+', 'skip': true() }, "
                    "    { 'kind': 'word', 'pattern': '[A-Za-z0-9_]+' } "
                    "  ] "
                    "}) "
                    "return string-join("
                    "  $lexer?tokenize('#define X&#10;  #include Y&#10;foo #bar') ! (?kind || ':' || ?value), "
                    "  '|')",
                .expected_output =
                    "directive:#define|word:X|nl:NL|directive:  #include|word:Y|nl:NL|word:foo|hash:#|word:bar"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_multi_mode_goto_push_pop(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'initial': 'code', "
                    "  'modes': { "
                    "    'code': [ "
                    "      { 'kind': 'ws', 'pattern': '\\s+', 'skip': true() }, "
                    "      { 'kind': 'c_open', 'pattern': '/\\*', 'skip': true(), 'push': 'comment' }, "
                    "      { 'kind': 'q_open', 'pattern': '\"', 'skip': true(), 'goto': 'str' }, "
                    "      { 'kind': 'ident', 'pattern': '[A-Za-z_]+' } "
                    "    ], "
                    "    'comment': [ "
                    "      { 'kind': 'c_open', 'pattern': '/\\*', 'skip': true(), 'push': 'comment' }, "
                    "      { 'kind': 'c_close', 'pattern': '\\*/', 'skip': true(), 'pop': true() }, "
                    "      { 'kind': 'c_body', 'pattern': '[^/*]+|[/*]', 'skip': true() } "
                    "    ], "
                    "    'str': [ "
                    "      { 'kind': 'q_close', 'pattern': '\"', 'skip': true(), 'goto': 'code' }, "
                    "      { 'kind': 'text', 'pattern': '[^\"]+' } "
                    "    ] "
                    "  } "
                    "}) "
                    "return string-join("
                    "  $lexer?tokenize('alpha /* outer /* inner */ still */ \"hello\" omega') ! (?kind || ':' || ?value), "
                    "  '|')",
                .expected_output = "ident:alpha|text:hello|ident:omega"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_tokenize_options_and_xml_format(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'ws', 'pattern': '[ \\t\\r\\n]+', 'skip': true() }, "
                    "    { 'kind': 'semi', 'pattern': ';' }, "
                    "    { 'kind': 'word', 'pattern': '[^ \\t\\r\\n;]+' } "
                    "  ] "
                    "}) "
                    "let $text := '\xCE\xB1\xCE\xB2&#10;  \xCE\xB3; \xCE\xB4' "
                    "let $tokens := lex:tokenize($lexer, $text, { 'positions': true(), 'stop-kind': 'semi' }) "
                    "return string-join($tokens ! (?kind || ':' || ?value || '@' || ?offset || ':' || ?line || ':' || ?column), '|')",
                .expected_output =
                    "word:\xCE\xB1\xCE\xB2@1:1:1|word:\xCE\xB3@6:2:3|semi:;@7:2:4"}));
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'ws', 'pattern': '[ \\t\\r\\n]+', 'skip': true() }, "
                    "    { 'kind': 'word', 'pattern': '[^ \\t\\r\\n]+' } "
                    "  ] "
                    "}) "
                    "let $tokens := lex:tokenize($lexer, '\xCE\xB1\xCE\xB2&#10;  \xCE\xB3\xCE\xB4', { 'start': 4, 'positions': true() }) "
                    "return string-join($tokens ! (?value || '@' || ?offset || ':' || ?line || ':' || ?column), '|')",
                .expected_output = "\xCE\xB3\xCE\xB4@6:2:3"}));
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'ws', 'pattern': ' +', 'skip': true() }, "
                    "    { 'kind': 'id', 'pattern': '[a-z]+' }, "
                    "    { 'kind': 'num', 'pattern': '[0-9]+' } "
                    "  ] "
                    "}) "
                    "let $doc := lex:tokenize($lexer, 'foo 12', { 'format': 'xml', 'positions': true() }) "
                    "return string-join($doc/tokens/token ! (@kind || ':' || string(.) || '@' || @offset || ':' || @line || ':' || @column), '|')",
                .expected_output = "id:foo@1:1:1|num:12@5:1:5"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_next_cursor_and_modes(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'modes': { "
                    "    'default': [ "
                    "      { 'kind': 'ws', 'pattern': '\\s+', 'skip': true() }, "
                    "      { 'kind': 'open', 'pattern': '\\[', 'push': 'inner' }, "
                    "      { 'kind': 'id', 'pattern': '[a-z]+' } "
                    "    ], "
                    "    'inner': [ "
                    "      { 'kind': 'close', 'pattern': '\\]', 'pop': true() }, "
                    "      { 'kind': 'num', 'pattern': '[0-9]+' } "
                    "    ] "
                    "  } "
                    "}) "
                    "let $s := '  ab [42]  ' "
                    "let $t1 := $lexer?next($s, 1) "
                    "let $t2 := lex:next($lexer, $s, $t1?next-offset, { 'mode-stack': $t1?mode-stack }) "
                    "let $t3 := lex:next($lexer, $s, $t2?next-offset, { 'mode-stack': $t2?mode-stack }) "
                    "let $t4 := lex:next($lexer, $s, $t3?next-offset, { 'mode-stack': $t3?mode-stack }) "
                    "let $t5 := lex:next($lexer, $s, $t4?next-offset, { 'mode-stack': $t4?mode-stack }) "
                    "return string-join(("
                    "  $t1?kind || ':' || $t1?value || ':' || $t1?offset || '->' || $t1?next-offset || ':' || $t1?mode,"
                    "  $t2?kind || ':' || $t2?value || ':' || $t2?mode || ':' || string-join($t2?mode-stack?*, '/'),"
                    "  $t3?kind || ':' || $t3?value || ':' || $t3?mode || ':' || string-join($t3?mode-stack?*, '/'),"
                    "  $t4?kind || ':' || $t4?value || ':' || $t4?mode || ':' || string-join($t4?mode-stack?*, '/'),"
                    "  if (empty($t5)) then 'EOF' else 'MORE'"
                    "), '|')",
                .expected_output =
                    "id:ab:3->5:default|open:[:inner:default/inner|num:42:inner:default/inner|close:]:default:default|EOF"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_mode_stack_across_next_and_scan_until(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    /* Nested template interpolation (`a ${`b ${x}`} c`) stepped across
       lex:scan-until AND lex:next with mode-stack, plus goto preserving
       parent frames and lex:tokenize starting from a mid-nesting mode-stack. */
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'initial': 'code', "
                    "  'modes': { "
                    "    'code': [ "
                    "      { 'kind': 'tpl_open', 'pattern': '`', 'push': 'tpl' }, "
                    "      { 'kind': 'brace_close', 'pattern': '\\}', 'pop': true() }, "
                    "      { 'kind': 'id', 'pattern': '[a-z]+' }, "
                    "      { 'kind': 'other', 'pattern': '[^`\\}a-z]+' } "
                    "    ], "
                    "    'tpl': [ "
                    "      { 'kind': 'interp', 'pattern': '\\$\\{', 'push': 'code' }, "
                    "      { 'kind': 'tpl_mid', 'pattern': ':', 'goto': 'tpl_tail' }, "
                    "      { 'kind': 'tpl_close', 'pattern': '`', 'pop': true() }, "
                    "      { 'kind': 'text', 'pattern': '[^`$:\\\\]+|.' } "
                    "    ], "
                    "    'tpl_tail': [ "
                    "      { 'kind': 'tpl_close', 'pattern': '`', 'pop': true() }, "
                    "      { 'kind': 'text', 'pattern': '[^`]+' } "
                    "    ] "
                    "  } "
                    "}) "
                    "let $src := '`hi ${`nested ${x}`} end` ok' "
                    "let $triggers := { 'tpl_open': true(), 'interp': true(), 'brace_close': true(), 'tpl_close': true() } "
                    "let $s1 := lex:scan-until($lexer, $src, 1, $triggers) "
                    "let $s2 := lex:scan-until($lexer, $src, $s1?next-offset, $triggers, { 'mode-stack': $s1?mode-stack }) "
                    "let $s3 := lex:scan-until($lexer, $src, $s2?next-offset, $triggers, { 'mode-stack': $s2?mode-stack }) "
                    "let $s4 := lex:scan-until($lexer, $src, $s3?next-offset, $triggers, { 'mode-stack': $s3?mode-stack }) "
                    "let $s5 := lex:scan-until($lexer, $src, $s4?next-offset, $triggers, { 'mode-stack': $s4?mode-stack }) "
                    "let $s6 := lex:scan-until($lexer, $src, $s5?next-offset, $triggers, { 'mode-stack': $s5?mode-stack }) "
                    "let $s7 := lex:scan-until($lexer, $src, $s6?next-offset, $triggers, { 'mode-stack': $s6?mode-stack }) "
                    "let $s8 := lex:scan-until($lexer, $src, $s7?next-offset, $triggers, { 'mode-stack': $s7?mode-stack }) "
                    "let $s9 := lex:scan-until($lexer, $src, $s8?next-offset, $triggers, { 'mode-stack': $s8?mode-stack }) "
                    "let $goto_res := lex:tokenize($lexer, '`a:b`z', {}) ! (?kind || ':' || ?value) "
                    "let $mid_tok := lex:tokenize($lexer, 'tail`done', { 'mode-stack': ['code', 'tpl'] }) ! (?kind || ':' || ?value) "
                    "return string-join(("
                    "  string-join($s1?mode-stack?*, '/'),"
                    "  $s2?passthrough || '@' || string-join($s2?mode-stack?*, '/'),"
                    "  string-join($s3?mode-stack?*, '/'),"
                    "  $s4?passthrough || '@' || string-join($s4?mode-stack?*, '/'),"
                    "  $s5?passthrough || '@' || string-join($s5?mode-stack?*, '/'),"
                    "  string-join($s6?mode-stack?*, '/'),"
                    "  string-join($s7?mode-stack?*, '/'),"
                    "  $s8?passthrough || '@' || string-join($s8?mode-stack?*, '/'),"
                    "  $s9?passthrough,"
                    "  string-join($goto_res, ','),"
                    "  string-join($mid_tok, ',')"
                    "), '|')",
                .expected_output =
                    "code/tpl|hi @code/tpl/code|code/tpl/code/tpl|nested @code/tpl/code/tpl/code|"
                    "x@code/tpl/code/tpl|code/tpl/code|code/tpl| end@code| ok|"
                    "tpl_open:`,text:a,tpl_mid::,text:b,tpl_close:`,id:z|"
                    "text:tail,tpl_close:`,id:done"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_scan_until_contiguous_spliced_and_maps(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'splice', 'pattern': '\\\\\\r?\\n', 'skip': true() }, "
                    "    { 'kind': 'comment', 'pattern': '/\\*[^*]*\\*+(?:[^/*][^*]*\\*+)*/', 'emit': ' ' }, "
                    "    { 'kind': 'string', 'pattern': '\"(?:[^\"\\\\]|\\\\.)*\"' }, "
                    "    { 'kind': 'ident', 'pattern': '[A-Za-z_][A-Za-z0-9_]*' }, "
                    "    { 'kind': 'other', 'pattern': '[^A-Za-z_\"/\\\\]+|.' } "
                    "  ] "
                    "}) "
                    "let $macros := map:put(map:put({ 'A': 1, 'B': 2 }, 'MAX', { 'body': '99' }), 'Z', 3) "
                    "let $s1 := $lexer?scan-until('int a = 1 + MAX;', 1, { 'ident': $macros }) "
                    "let $s2 := $lexer?scan-until('int/*c*/a = \"MAX\";\\&#10;int b = MAX;', 1, { 'ident': $macros }) "
                    "let $s3 := lex:scan-until($lexer, 'skip until STOP here', 1, { 'ident': { 'STOP': true() } }, { 'collect': false() }) "
                    "let $s4 := $lexer?scan-until('no trigger here', 1, { 'ident': { 'NOPE': true() } }) "
                    "return string-join(("
                    "  $s1?passthrough || '#' || $s1?token?value || '@' || $s1?next-offset,"
                    "  $s2?passthrough || '#' || $s2?token?value,"
                    "  '[' || $s3?passthrough || ']' || $s3?token?value,"
                    "  $s4?passthrough || ':' || (if (empty($s4?token)) then 'EOF' else 'HIT') || '@' || $s4?next-offset"
                    "), '|')",
                .expected_output =
                    "int a = 1 + #MAX@16|int a = \"MAX\";int b = #MAX|[]STOP|no trigger here:EOF@16"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_error_codes(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    static const error_expectation cases[] = {
        {PROLOG "lex:compile({})", "urn:sxml:lex", "invalid-spec"},
        {PROLOG "lex:compile({ 'rules': [] })", "urn:sxml:lex", "invalid-spec"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'e', 'pattern': 'a*' } ] })",
         "urn:sxml:lex", "invalid-spec"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'b', 'pattern': '[z-a]' } ] })",
         "urn:sxml:lex", "invalid-spec"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'b', 'pattern': '(abc' } ] })",
         "urn:sxml:lex", "invalid-spec"},
        {PROLOG "lex:tokenize({ 'tokenize': 1 }, 'abc')", "urn:sxml:lex",
         "invalid-spec"},
        {PROLOG "let $l := lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': 'a' } ] }) "
                "return lex:tokenize($l, 'a', { 'bogus': true() })",
         "urn:sxml:lex", "invalid-spec"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': '^abc' } ] })",
         "urn:sxml:lex", "non-regular-pattern"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': 'abc$' } ] })",
         "urn:sxml:lex", "non-regular-pattern"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': '(a)\\1' } ] })",
         "urn:sxml:lex", "non-regular-pattern"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': 'a(?=b)' } ] })",
         "urn:sxml:lex", "non-regular-pattern"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': 'a+?' } ] })",
         "urn:sxml:lex", "non-regular-pattern"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': '\\bword' } ] })",
         "urn:sxml:lex", "non-regular-pattern"},
        {PROLOG "lex:compile({ 'initial': 'missing', 'modes': { 'a': [ { 'kind': 'k', 'pattern': 'a' } ] } })",
         "urn:sxml:lex", "unknown-mode"},
        {PROLOG "lex:compile({ 'modes': { 'default': [ { 'kind': 'k', 'pattern': 'a', 'goto': 'nope' } ] } })",
         "urn:sxml:lex", "unknown-mode"},
        {PROLOG "let $l := lex:compile({ 'rules': [ { 'kind': 'k', 'pattern': 'a' } ] }) "
                "return lex:next($l, 'a', 1, { 'mode': 'nope' })",
         "urn:sxml:lex", "unknown-mode"},
        {PROLOG "let $l := lex:compile({ 'rules': [ { 'kind': 'k', 'pattern': 'a' } ] }) "
                "return lex:next($l, 'a', 1, { 'mode-stack': ['default', 'nope'] })",
         "urn:sxml:lex", "unknown-mode"},
        {PROLOG "let $l := lex:compile({ 'rules': [ { 'kind': 'k', 'pattern': 'a' } ] }) "
                "return lex:next($l, 'a', 1, { 'mode-stack': [] })",
         "urn:sxml:lex", "invalid-spec"},
        {PROLOG "let $l := lex:compile({ 'rules': [ { 'kind': 'k', 'pattern': 'a' } ] }) "
                "return lex:scan-until($l, 'a', 1, {}, { 'mode': 'default', 'mode-stack': ['default'] })",
         "urn:sxml:lex", "invalid-spec"},
        {PROLOG "let $l := lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': 'a+' } ] }) "
                "return $l?tokenize('aa!')",
         "urn:sxml:lex", "unmatched"},
        {PROLOG "let $l := lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': 'a+' } ] }) "
                "return $l?next('!', 1)",
         "urn:sxml:lex", "unmatched"},
        {PROLOG "lex:compile({ 'rules': [ { 'kind': 'a', 'pattern': 'a{300}' } ] })",
         "urn:sxml:lex", "pattern-too-complex"},
    };
    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]);
         index += 1U) {
        SXML_TEST_EXPECT(state, expect_error(&fixture, cases[index]));
    }
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_c_preprocessor_end_to_end(sxml_test_state *state) {
    lex_fixture fixture = {0};
    SXML_TEST_EXPECT(
        state, fixture_create(&(fixture_options){.enables_feature = true},
                              &fixture) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        expect_output(
            &fixture,
            (query_expectation){
                .query_text =
                    PROLOG
                    "declare function local:preprocess("
                    "  $lexer as map(*), $src as xs:string, $pos as xs:integer, "
                    "  $macros as map(*), $active as xs:boolean, $out as xs:string*"
                    ") as xs:string { "
                    "  let $triggers := if ($active) "
                    "    then { 'directive': true(), 'ident': $macros } "
                    "    else { 'directive': true() } "
                    "  let $step := lex:scan-until($lexer, $src, $pos, $triggers, { 'collect': $active }) "
                    "  let $out := ($out, $step?passthrough) "
                    "  let $tok := $step?token "
                    "  return if (empty($tok)) then string-join($out) "
                    "  else if ($tok?kind eq 'directive') then ( "
                    "    let $line := normalize-space($tok?value) "
                    "    return if (starts-with($line, '#if 0')) then "
                    "      local:preprocess($lexer, $src, $step?next-offset, $macros, false(), $out) "
                    "    else if (starts-with($line, '#endif')) then "
                    "      local:preprocess($lexer, $src, $step?next-offset, $macros, true(), $out) "
                    "    else if ($active and starts-with($line, '#define ')) then ( "
                    "      let $rest := substring-after($line, '#define ') "
                    "      let $name := substring-before($rest, ' ') "
                    "      let $body := substring-after($rest, ' ') "
                    "      return local:preprocess($lexer, $src, $step?next-offset, map:put($macros, $name, $body), $active, $out) "
                    "    ) else "
                    "      local:preprocess($lexer, $src, $step?next-offset, $macros, $active, $out) "
                    "  ) else ( "
                    "    let $replacement := $macros($tok?value) "
                    "    return local:preprocess($lexer, $src, $step?next-offset, $macros, $active, ($out, $replacement)) "
                    "  ) "
                    "}; "
                    "let $lexer := lex:compile({ "
                    "  'rules': [ "
                    "    { 'kind': 'splice', 'pattern': '\\\\\\r?\\n', 'skip': true() }, "
                    "    { 'kind': 'directive', 'pattern': '[ \\t]*#[^\\r\\n]*\\r?\\n?', 'bol': true() }, "
                    "    { 'kind': 'bcomment', 'pattern': '/\\*[^*]*\\*+(?:[^/*][^*]*\\*+)*/', 'emit': ' ' }, "
                    "    { 'kind': 'lcomment', 'pattern': '//[^\\r\\n]*', 'emit': ' ' }, "
                    "    { 'kind': 'string', 'pattern': '\"(?:[^\"\\\\]|\\\\.)*\"' }, "
                    "    { 'kind': 'ident', 'pattern': '[A-Za-z_][A-Za-z0-9_]*' }, "
                    "    { 'kind': 'nl', 'pattern': '\\r?\\n' }, "
                    "    { 'kind': 'other', 'pattern': '[^A-Za-z_\"/\\\\\\r\\n]+|.' } "
                    "  ] "
                    "}) "
                    "let $c := '#define LIMIT 128&#10;"
                    "#define TYPE int&#10;"
                    "#if 0&#10;"
                    "TYPE dead = LIMIT;&#10;"
                    "#endif&#10;"
                    "TYPE/*c*/x = LIMIT; // LIMIT&#10;"
                    "const char *s = \"LIMIT\";' "
                    "return local:preprocess($lexer, $c, 1, {}, true(), ())",
                .expected_output =
                    "int x = 128;  \nconst char *s = \"LIMIT\";"}));
    SXML_TEST_EXPECT(state, fixture_destroy(&fixture));
}

static void test_oom_allocation_failure_sweep(sxml_test_state *state) {
    const sxml_lex_rule_spec default_rules[4] = {
        {.kind = TEXT("ws"), .pattern = TEXT("[ \t\r\n]+"), .skip = true},
        {.kind = TEXT("dir"),
         .pattern = TEXT("#[A-Za-z]+"),
         .at_beginning_of_line = true},
        {.kind = TEXT("comment"),
         .pattern = TEXT("/\\*"),
         .skip = true,
         .action = SXML_LEX_MODE_ACTION_PUSH,
         .target_mode_name = TEXT("comment")},
        {.kind = TEXT("ident"), .pattern = TEXT("[A-Za-z_][A-Za-z0-9_]{0,3}")},
    };
    const sxml_lex_rule_spec comment_rules[2] = {
        {.kind = TEXT("end"),
         .pattern = TEXT("\\*/"),
         .skip = true,
         .action = SXML_LEX_MODE_ACTION_POP},
        {.kind = TEXT("body"), .pattern = TEXT("[^*]+|\\*"), .skip = true},
    };
    const sxml_lex_mode_spec modes[2] = {
        {.name = TEXT("default"), .rules = default_rules, .rule_count = 4U},
        {.name = TEXT("comment"), .rules = comment_rules, .rule_count = 2U},
    };
    const sxml_lex_compile_spec spec = {
        .modes = modes,
        .mode_count = 2U,
        .initial_mode_name = TEXT("default"),
    };

    sxml_counting_allocator *measure = NULL;
    SXML_TEST_EXPECT(state, sxml_counting_allocator_create(
                                sxml_default_allocator(),
                                &(sxml_counting_allocator_configuration){
                                    .backing_allocator =
                                        sxml_default_allocator(),
                                    .failing_allocation_number = 0},
                                &measure) == SXML_STATUS_OK);
    sxml_lex_compile_result baseline = {0};
    SXML_TEST_EXPECT(state, sxml_compiled_lexer_create(
                                sxml_counting_allocator_as_allocator(measure),
                                &spec, &baseline) == SXML_STATUS_OK);
    const uint64_t total_allocations =
        sxml_counting_allocator_read_counts(measure).attempted_allocation_count;
    sxml_compiled_lexer_release(baseline.lexer);
    SXML_TEST_EXPECT(
        state,
        sxml_counting_allocator_read_counts(measure).live_allocation_count == 0);
    sxml_counting_allocator_destroy(measure);
    SXML_TEST_EXPECT(state, total_allocations > 5U);

    for (uint64_t fail_at = 1U; fail_at <= total_allocations; fail_at += 1U) {
        sxml_counting_allocator *failing = NULL;
        SXML_TEST_EXPECT(state,
                         sxml_counting_allocator_create(
                             sxml_default_allocator(),
                             &(sxml_counting_allocator_configuration){
                                 .backing_allocator = sxml_default_allocator(),
                                 .failing_allocation_number = fail_at},
                             &failing) == SXML_STATUS_OK);
        sxml_lex_compile_result attempt = {0};
        const sxml_status status = sxml_compiled_lexer_create(
            sxml_counting_allocator_as_allocator(failing), &spec, &attempt);
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OUT_OF_MEMORY);
        SXML_TEST_EXPECT(state, attempt.lexer == NULL);
        SXML_TEST_EXPECT(
            state,
            sxml_counting_allocator_read_counts(failing).live_allocation_count ==
                0);
        sxml_counting_allocator_destroy(failing);
    }
}

static const sxml_test_case lex_test_cases[] = {
    {.name = "feature_registration_and_absence",
     .function = test_feature_registration_and_absence},
    {.name = "single_mode_tokenize_maximal_munch",
     .function = test_single_mode_tokenize_maximal_munch},
    {.name = "regex_constructs_and_utf8",
     .function = test_regex_constructs_and_utf8},
    {.name = "bol_rules", .function = test_bol_rules},
    {.name = "multi_mode_goto_push_pop",
     .function = test_multi_mode_goto_push_pop},
    {.name = "tokenize_options_and_xml_format",
     .function = test_tokenize_options_and_xml_format},
    {.name = "next_cursor_and_modes", .function = test_next_cursor_and_modes},
    {.name = "mode_stack_across_next_and_scan_until",
     .function = test_mode_stack_across_next_and_scan_until},
    {.name = "scan_until_contiguous_spliced_and_maps",
     .function = test_scan_until_contiguous_spliced_and_maps},
    {.name = "error_codes", .function = test_error_codes},
    {.name = "c_preprocessor_end_to_end",
     .function = test_c_preprocessor_end_to_end},
    {.name = "oom_allocation_failure_sweep",
     .function = test_oom_allocation_failure_sweep},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){
            .name = "lex",
            .cases = lex_test_cases,
            .case_count = SXML_TEST_COUNT(lex_test_cases),
        },
        (sxml_test_command_line){
            .argument_count = argument_count,
            .arguments = arguments,
        });
}
