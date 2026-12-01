/* Counts parsing, static analysis, and code generation for a query. */
#include "sxml_host.h"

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

static bool compile_and_release(sxml_host_processor *processor, bool is_xpath, sxml_byte_view text) {
    if (is_xpath) {
        sxml_host_expression *expression = sxml_host_compile(
            processor, &(sxml_host_compile_request){.expression_text = text});
        if (expression == NULL) {
            return false;
        }
        sxml_host_expression_destroy(expression);
    } else {
        sxml_host_query *query = sxml_host_query_compile(
            processor, &(sxml_host_query_compile_request){.query_text = text});
        if (query == NULL) {
            return false;
        }
        sxml_host_query_destroy(query);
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
    sxml_host_processor *processors[REPEATS];
    bool compiled[REPEATS];
    for (size_t iteration = 0; iteration < REPEATS; iteration += 1) {
        processors[iteration] = sxml_host_processor_create(
            &(sxml_host_processor_configuration){.feature_mask = UINT32_MAX});
        if (processors[iteration] == NULL) {
            fail("Could not create query processor");
        }
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (size_t iteration = 0; iteration < REPEATS; iteration += 1) {
        compiled[iteration] = compile_and_release(processors[iteration], is_xpath, text);
    }
    CALLGRIND_TOGGLE_COLLECT;
    bool succeeded = true;
    for (size_t iteration = 0; iteration < REPEATS; iteration += 1) {
        if (!compiled[iteration]) {
            const sxml_byte_view description = sxml_host_error_of(processors[iteration])->description;
            fprintf(stderr, "Could not compile query: %.*s\n",
                    (int)description.byte_count, description.bytes);
            succeeded = false;
        }
        sxml_host_processor_destroy(processors[iteration]);
    }
    free((void *)text.bytes);
    return succeeded ? EXIT_SUCCESS : EXIT_FAILURE;
}
