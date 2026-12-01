#include "sxml_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <valgrind/callgrind.h>

static void fail(const sxml_host_processor *host, const char *description) {
    fprintf(stderr, "%s\n", description);
    if (host != NULL) {
        const sxml_host_error *error = sxml_host_error_of(host);
        if (error->description.byte_count != 0) {
            fprintf(stderr, "%.*s\n", (int)error->description.byte_count,
                    error->description.bytes);
        }
    }
    exit(EXIT_FAILURE);
}

static sxml_byte_view read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL || fseek(file, 0, SEEK_END) != 0) {
        fail(NULL, path);
    }
    const long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fail(NULL, path);
    }
    uint8_t *bytes = malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, file) != (size_t)length) {
        fail(NULL, path);
    }
    fclose(file);
    return (sxml_byte_view){.bytes = bytes, .byte_count = (size_t)length};
}

int main(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        fail(NULL, "Usage: sxml_basex_compare QUERY DOCUMENT [WARMUP_COUNT]");
    }
    unsigned long warmup_count = 1;
    if (argc == 4) {
        char *end = NULL;
        warmup_count = strtoul(argv[3], &end, 10);
        if (end == argv[3] || *end != '\0' || warmup_count > 32) {
            fail(NULL, "WARMUP_COUNT must be an integer from 0 to 32");
        }
    }
    const sxml_byte_view input = read_file(argv[2]);
    const sxml_byte_view query_text = read_file(argv[1]);
    sxml_host_processor *host = sxml_host_processor_create(
        &(sxml_host_processor_configuration){.feature_mask = UINT32_MAX});
    if (host == NULL) {
        fail(NULL, "Could not create XQuery processor");
    }
    sxml_host_value *document = sxml_host_parse(
        host, &(sxml_host_parse_request){.input = input});
    if (document == NULL) {
        fail(host, "Could not parse document");
    }
    sxml_host_query *query = sxml_host_query_compile(
        host, &(sxml_host_query_compile_request){.query_text = query_text});
    if (query == NULL) {
        fail(host, "Could not compile query");
    }
    sxml_host_query_evaluate_request request = {.context_value = document};
    for (unsigned long repeat = 0; repeat < warmup_count; repeat += 1) {
        sxml_host_value *warmup = sxml_host_query_evaluate(query, &request);
        if (warmup == NULL) {
            fail(host, "Warm-up query failed");
        }
        sxml_host_value_release(warmup);
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned repeat = 0; repeat < 3; ++repeat) {
        sxml_host_value *value = sxml_host_query_evaluate(query, &request);
        if (value == NULL) {
            fail(host, "Query failed");
        }
        sxml_host_value_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_host_value *result = sxml_host_query_evaluate(query, &request);
    if (result == NULL || sxml_host_query_serialize(query, result) != SXML_STATUS_OK) {
        fail(host, "Could not serialize result");
    }
    const sxml_byte_view output = *sxml_host_output_of(host);
    if (fwrite(output.bytes, 1, output.byte_count, stdout) != output.byte_count) {
        fail(NULL, "Could not write result");
    }
    sxml_host_value_release(result);
    sxml_host_query_destroy(query);
    sxml_host_value_release(document);
    if (sxml_host_processor_destroy(host) != 0) {
        fail(NULL, "Processor leaked allocations");
    }
    free((void *)input.bytes);
    free((void *)query_text.bytes);
    return EXIT_SUCCESS;
}
