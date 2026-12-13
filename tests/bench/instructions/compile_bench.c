/* Counts parsing, static analysis, and code generation for a query. */
#include "bench.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <valgrind/callgrind.h>

static void fail(const char *message) {
    fprintf(stderr, "%s\n", message);
    exit(EXIT_FAILURE);
}

static sxml_byte_view read_source(const char *path) {
    FILE *source = fopen(path, "rb");
    if (source == NULL || fseek(source, 0, SEEK_END) != 0) {
        fail("Could not open query source");
    }
    const long length = ftell(source);
    if (length <= 0 || fseek(source, 0, SEEK_SET) != 0) {
        fail("Could not read query source size");
    }
    uint8_t *bytes = malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, source) != (size_t)length) {
        fail("Could not read query source");
    }
    fclose(source);
    return (sxml_byte_view){.bytes = bytes, .byte_count = (size_t)length};
}

static bool compile_and_release(bench *run, bool is_xpath, sxml_byte_view text) {
    if (is_xpath) {
        sxml_xpath_expression *expression = NULL;
        if (sxml_xpath_expression_create(
                run->allocator,
                &(sxml_xpath_expression_configuration){
                    .processor = run->processor, .expression_text = text, .error_record = &run->error},
                &expression) != SXML_STATUS_OK) {
            return false;
        }
        sxml_xpath_expression_destroy(expression);
    } else {
        sxml_xquery_query *query = NULL;
        if (sxml_xquery_query_create(
                run->allocator,
                &(sxml_xquery_query_configuration){
                    .processor = run->processor, .expression_text = text, .error_record = &run->error},
                &query) != SXML_STATUS_OK) {
            return false;
        }
        sxml_xquery_query_destroy(query);
    }
    return true;
}

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[1], "xpath") != 0 && strcmp(argv[1], "xquery") != 0)) {
        fail("Usage: instruction_compile xpath|xquery QUERY");
    }
    const bool is_xpath = strcmp(argv[1], "xpath") == 0;
    const sxml_byte_view text = read_source(argv[2]);
    enum { REPEATS = 3 };
    bench processors[REPEATS];
    bool compiled[REPEATS];
    for (size_t iteration = 0; iteration < REPEATS; iteration += 1) {
        bench_create(&processors[iteration], (bench_configuration){0});
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (size_t iteration = 0; iteration < REPEATS; iteration += 1) {
        compiled[iteration] = compile_and_release(&processors[iteration], is_xpath, text);
    }
    CALLGRIND_TOGGLE_COLLECT;
    bool succeeded = true;
    for (size_t iteration = 0; iteration < REPEATS; iteration += 1) {
        if (!compiled[iteration]) {
            const sxml_byte_view description = processors[iteration].error.diagnostic.description;
            fprintf(stderr, "Could not compile query: %.*s\n",
                    (int)description.byte_count, description.bytes);
            succeeded = false;
        }
        bench_destroy(&processors[iteration]);
    }
    free((void *)text.bytes);
    return succeeded ? EXIT_SUCCESS : EXIT_FAILURE;
}
