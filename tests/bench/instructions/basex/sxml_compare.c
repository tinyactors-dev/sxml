#include "arena_join.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

typedef struct evaluation_settings {
    unsigned long warmup_count;
    unsigned long evaluations;
    arena_join_mode evaluation_mode;
    bool use_arena;
    bool dump_stats;
    bool prepares_only;
} evaluation_settings;

static void run_query(sxml_host_processor *host, sxml_host_value *document, const char *path,
                      FILE *destination, evaluation_settings settings) {
    const sxml_byte_view query_text = read_file(path);
    if (settings.prepares_only) {
        CALLGRIND_START_INSTRUMENTATION;
        CALLGRIND_TOGGLE_COLLECT;
    }
    sxml_host_query *query = sxml_host_query_compile(
        host, &(sxml_host_query_compile_request){.query_text = query_text});
    if (settings.prepares_only) {
        CALLGRIND_TOGGLE_COLLECT;
        if (settings.dump_stats) {
            CALLGRIND_DUMP_STATS;
        }
        CALLGRIND_STOP_INSTRUMENTATION;
    }
    if (query == NULL) {
        fail(host, "Could not compile query");
    }
    if (settings.prepares_only) {
        if (fputs("prepared", destination) < 0) {
            fail(NULL, "Could not write result");
        }
        sxml_host_query_destroy(query);
        free((void *)query_text.bytes);
        return;
    }
    arena_join *join = settings.use_arena ? arena_join_create(document) : NULL;
    sxml_host_query_evaluate_request request = {.context_value = document};
    for (unsigned long repeat = 0; repeat < settings.warmup_count; repeat += 1) {
        sxml_host_value *warmup =
            join == NULL ? sxml_host_query_evaluate(query, &request)
                         : arena_join_evaluate(join, settings.evaluation_mode);
        if (warmup == NULL) {
            fail(host, "Warm-up query failed");
        }
        sxml_host_value_release(warmup);
    }
    CALLGRIND_START_INSTRUMENTATION;
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned repeat = 0; repeat < settings.evaluations; ++repeat) {
        sxml_host_value *value =
            join == NULL ? sxml_host_query_evaluate(query, &request)
                         : arena_join_evaluate(join, settings.evaluation_mode);
        if (value == NULL) {
            fail(host, "Query failed");
        }
        sxml_host_value_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    if (settings.dump_stats) {
        CALLGRIND_DUMP_STATS;
    }
    CALLGRIND_STOP_INSTRUMENTATION;
    sxml_host_value *result =
        join == NULL ? sxml_host_query_evaluate(query, &request)
                     : arena_join_evaluate(join, settings.evaluation_mode);
    if (result == NULL || sxml_host_query_serialize(query, result) != SXML_STATUS_OK) {
        fail(host, "Could not serialize result");
    }
    const sxml_byte_view output = *sxml_host_output_of(host);
    if (fwrite(output.bytes, 1, output.byte_count, destination) != output.byte_count) {
        fail(NULL, "Could not write result");
    }
    sxml_host_value_release(result);
    arena_join_destroy(join);
    sxml_host_query_destroy(query);
    free((void *)query_text.bytes);
}

static void run_batch(sxml_host_processor *host, sxml_host_value *document, const char *path,
                      evaluation_settings settings) {
    const sxml_byte_view contents = read_file(path);
    char *line = (char *)contents.bytes;
    const char *end = line + contents.byte_count;
    settings.dump_stats = true;
    while (line != end) {
        char *newline = memchr(line, '\n', (size_t)(end - line));
        if (newline == NULL) {
            fail(NULL, "Batch manifest must end with a newline");
        }
        *newline = '\0';
        char *tab = strchr(line, '\t');
        if (tab == NULL || tab == line || tab[1] == '\0' || strchr(tab + 1, '\t') != NULL) {
            fail(NULL, "Batch manifest requires a query and result path per line");
        }
        *tab = '\0';
        FILE *destination = fopen(tab + 1, "wb");
        if (destination == NULL) {
            fail(NULL, "Could not open batch result file");
        }
        run_query(host, document, line, destination, settings);
        if (fclose(destination) != 0) {
            fail(NULL, "Could not close batch result file");
        }
        line = newline + 1;
    }
    free((void *)contents.bytes);
}

int main(int argc, char **argv) {
    if (argc < 3 || argc > 5) {
        fail(NULL, "Usage: sxml_basex_compare QUERY DOCUMENT "
                   "[WARMUP_COUNT [MODE]]\n"
                   "Modes: arena-fresh, arena-reuse, arena-project, arena-group-counts, "
                   "arena-group-items, arena-extract-late, arena-extract-eager, xquery-context");
    }
    unsigned long warmup_count = 1;
    if (argc >= 4) {
        char *end = NULL;
        warmup_count = strtoul(argv[3], &end, 10);
        if (end == argv[3] || *end != '\0' || warmup_count > 32) {
            fail(NULL, "WARMUP_COUNT must be an integer from 0 to 32");
        }
    }
    const char *phase = getenv("SXML_BENCH_PHASE");
    const bool batch_costs = phase != NULL && strcmp(phase, "batch-costs") == 0;
    const bool batch = batch_costs || (phase != NULL && strcmp(phase, "batch") == 0);
    const bool loads_only = phase != NULL && strcmp(phase, "load") == 0;
    const bool measures_load = loads_only || batch_costs;
    const bool prepares_only = batch_costs || (phase != NULL && strcmp(phase, "prepare") == 0);
    if ((phase != NULL && !loads_only && !prepares_only && !batch && strcmp(phase, "evaluate") != 0) ||
        ((loads_only || prepares_only || batch) && argc == 5)) {
        fail(NULL, "SXML_BENCH_PHASE must be evaluate, batch, batch-costs, prepare, or load (XML input only)");
    }
    unsigned long evaluations = 3;
    const char *requested = getenv("SXML_BENCH_EVALUATIONS");
    if (requested != NULL) {
        char *end = NULL;
        evaluations = strtoul(requested, &end, 10);
        if (end == requested || *end != '\0' || evaluations < 1 || evaluations > 32) {
            fail(NULL, "SXML_BENCH_EVALUATIONS must be an integer from 1 to 32");
        }
    }
    arena_join_mode evaluation_mode = ARENA_JOIN_FRESH;
    const bool context_is_query = argc == 5 && strcmp(argv[4], "xquery-context") == 0;
    if (argc == 5 && !context_is_query) {
        const struct {
            const char *name;
            arena_join_mode mode;
        } modes[] = {
            {"arena-fresh", ARENA_JOIN_FRESH},
            {"arena-reuse", ARENA_JOIN_REUSE},
            {"arena-project", ARENA_JOIN_PROJECT},
            {"arena-group-counts", ARENA_GROUP_COUNTS},
            {"arena-group-items", ARENA_GROUP_ITEMS},
            {"arena-extract-late", ARENA_EXTRACT_LATE},
            {"arena-extract-eager", ARENA_EXTRACT_EAGER},
        };
        bool found = false;
        for (size_t index = 0; index < sizeof(modes) / sizeof(*modes); ++index) {
            if (strcmp(argv[4], modes[index].name) == 0) {
                evaluation_mode = modes[index].mode;
                found = true;
                break;
            }
        }
        if (!found) {
            fail(NULL, "Unknown arena evaluation mode");
        }
    }
    const sxml_byte_view input = read_file(argv[2]);
    const char *step_limit = getenv("SXML_BENCH_MAX_STEPS");
    uint64_t maximum_steps = 0;
    if (step_limit != NULL) {
        char *end = NULL;
        errno = 0;
        maximum_steps = strtoull(step_limit, &end, 10);
        if (errno == ERANGE || *step_limit < '0' || *step_limit > '9' || *end != '\0') {
            fail(NULL, "SXML_BENCH_MAX_STEPS must be an unsigned integer");
        }
    }
    sxml_host_processor *host = sxml_host_processor_create(
        &(sxml_host_processor_configuration){.feature_mask = UINT32_MAX,
                                             .maximum_evaluation_step_count = maximum_steps});
    if (host == NULL) {
        fail(NULL, "Could not create XQuery processor");
    }
    sxml_host_value *document;
    if (context_is_query) {
        sxml_host_query *setup = sxml_host_query_compile(
            host, &(sxml_host_query_compile_request){.query_text = input});
        if (setup == NULL) {
            fail(host, "Could not compile context query");
        }
        document = sxml_host_query_evaluate(setup, &(sxml_host_query_evaluate_request){0});
        sxml_host_query_destroy(setup);
    } else {
        if (measures_load) {
            CALLGRIND_START_INSTRUMENTATION;
            CALLGRIND_TOGGLE_COLLECT;
        }
        document = sxml_host_parse(host, &(sxml_host_parse_request){.input = input});
        if (measures_load) {
            CALLGRIND_TOGGLE_COLLECT;
            if (batch_costs) {
                CALLGRIND_DUMP_STATS;
            }
            CALLGRIND_STOP_INSTRUMENTATION;
        }
    }
    if (document == NULL) {
        fail(host, "Could not create context item");
    }
    if (loads_only) {
        sxml_host_value_release(document);
        if (sxml_host_processor_destroy(host) != 0) {
            fail(NULL, "Processor leaked allocations");
        }
        free((void *)input.bytes);
        return fputs("loaded", stdout) < 0 ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    const evaluation_settings settings = {
        .warmup_count = warmup_count, .evaluations = evaluations, .evaluation_mode = evaluation_mode,
        .use_arena = argc == 5 && !context_is_query, .prepares_only = prepares_only};
    if (batch) {
        run_batch(host, document, argv[1], settings);
    } else {
        run_query(host, document, argv[1], stdout, settings);
    }
    sxml_host_value_release(document);
    if (sxml_host_processor_destroy(host) != 0) {
        fail(NULL, "Processor leaked allocations");
    }
    free((void *)input.bytes);
    return EXIT_SUCCESS;
}
