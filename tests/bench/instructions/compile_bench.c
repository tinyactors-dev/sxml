/* Counts parsing, static analysis, and code generation for a query. */
#include "bench.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <valgrind/callgrind.h>

static void fail(const char *message) {
    (void)fprintf(stderr, "%s\n", message);
    exit(EXIT_FAILURE);
}

/* The bytes of the file at path, from the default allocator. */
static sxml_byte_view read_source(const char *path) {
    FILE *source = fopen(path, "rb");
    if (source == NULL || fseek(source, 0, SEEK_END) != 0) {
        fail("Could not open query source");
    }
    const long length = ftell(source);
    if (length <= 0 || fseek(source, 0, SEEK_SET) != 0) {
        fail("Could not read query source size");
    }
    uint8_t *bytes = sxml_bench_allocate(sxml_default_allocator(), (size_t)length);
    if (fread(bytes, 1, (size_t)length, source) != (size_t)length) {
        fail("Could not read query source");
    }
    (void)fclose(source);
    return (sxml_byte_view){.bytes = bytes, .byte_count = (size_t)length};
}

static bool compile_xpath_and_release(bench *run, sxml_byte_view text) {
    sxml_xpath_expression *expression = NULL;
    if (sxml_xpath_expression_create(
            run->allocator,
            &(sxml_xpath_expression_configuration){
                .processor = run->processor, .expression_text = text, .error_record = &run->error},
            &expression) != SXML_STATUS_OK) {
        return false;
    }
    sxml_xpath_expression_destroy(expression);
    return true;
}

static bool compile_xquery_and_release(bench *run, sxml_byte_view text) {
    sxml_xquery_query *query = NULL;
    if (sxml_xquery_query_create(run->allocator,
                                 &(sxml_xquery_query_configuration){.processor = run->processor,
                                                                    .expression_text = text,
                                                                    .error_record = &run->error},
                                 &query) != SXML_STATUS_OK) {
        return false;
    }
    sxml_xquery_query_destroy(query);
    return true;
}

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[1], "xpath") != 0 && strcmp(argv[1], "xquery") != 0)) {
        fail("Usage: instruction_compile xpath|xquery QUERY");
    }
    const bool is_xpath = strcmp(argv[1], "xpath") == 0;
    const sxml_byte_view text = read_source(argv[2]);
    enum { SXML_BENCH_REPEAT_COUNT = 3 };
    bench processors[SXML_BENCH_REPEAT_COUNT];
    bool compiled[SXML_BENCH_REPEAT_COUNT];
    for (size_t iteration = 0; iteration < SXML_BENCH_REPEAT_COUNT; iteration += 1) {
        sxml_bench_create(&processors[iteration], (bench_configuration){0});
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (size_t iteration = 0; iteration < SXML_BENCH_REPEAT_COUNT; iteration += 1) {
        compiled[iteration] = is_xpath ? compile_xpath_and_release(&processors[iteration], text)
                                       : compile_xquery_and_release(&processors[iteration], text);
    }
    CALLGRIND_TOGGLE_COLLECT;
    bool succeeded = true;
    for (size_t iteration = 0; iteration < SXML_BENCH_REPEAT_COUNT; iteration += 1) {
        if (!compiled[iteration]) {
            const sxml_byte_view description = processors[iteration].error.diagnostic.description;
            (void)fprintf(stderr, "Could not compile query: %.*s\n", (int)description.byte_count,
                          description.bytes);
            succeeded = false;
        }
        sxml_bench_destroy(&processors[iteration]);
    }
    sxml_allocator_release(sxml_default_allocator(), (void *)text.bytes);
    return succeeded ? EXIT_SUCCESS : EXIT_FAILURE;
}
