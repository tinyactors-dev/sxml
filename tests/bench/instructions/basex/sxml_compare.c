#include "arena_join.h"
#include "sxml/xquery.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <valgrind/callgrind.h>

static void fail(const bench *host, const char *description) { sxml_bench_fail(host, description); }

/* The bytes of the file at path, from the default allocator. */
static sxml_byte_view read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL || fseek(file, 0, SEEK_END) != 0) {
        fail(NULL, path);
    }
    const long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fail(NULL, path);
    }
    uint8_t *bytes = sxml_bench_allocate(sxml_default_allocator(), (size_t)length);
    if (fread(bytes, 1, (size_t)length, file) != (size_t)length) {
        fail(NULL, path);
    }
    (void)fclose(file);
    return (sxml_byte_view){.bytes = bytes, .byte_count = (size_t)length};
}

static void release_file(sxml_byte_view contents) {
    sxml_allocator_release(sxml_default_allocator(), (void *)contents.bytes);
}

typedef struct evaluation_settings {
    unsigned long warmup_count;
    unsigned long evaluations;
    arena_join_mode evaluation_mode;
    bool use_arena;
    bool dump_stats;
    bool prepares_only;
} evaluation_settings;

/* What every query of a comparison shares: the processor, the context
   document and the settings. */
typedef struct comparison {
    bench *host;
    sxml_sequence document;
    evaluation_settings settings;
} comparison;

/* One query file and the stream that receives its serialized result. */
typedef struct query_job {
    const char *path;
    FILE *destination;
} query_job;

/* One query over one document: through the arena join when there is one. */
typedef struct query_run {
    bench *host;
    const sxml_xquery_query *query;
    sxml_xquery_evaluation_request request;
    arena_join *join;
    arena_join_mode evaluation_mode;
} query_run;

static sxml_sequence evaluate(const query_run *run, const char *description) {
    if (run->join != NULL) {
        return sxml_arena_join_evaluate(run->join, run->evaluation_mode);
    }
    sxml_sequence value;
    if (sxml_xquery_query_evaluate(run->query, &run->request, &value) != SXML_STATUS_OK) {
        fail(run->host, description);
    }
    return value;
}

static void run_query(const comparison *shared, query_job job) {
    bench *host = shared->host;
    const sxml_sequence document = shared->document;
    const evaluation_settings settings = shared->settings;
    FILE *destination = job.destination;
    const sxml_byte_view query_text = read_file(job.path);
    if (settings.prepares_only) {
        CALLGRIND_START_INSTRUMENTATION;
        CALLGRIND_TOGGLE_COLLECT;
    }
    sxml_xquery_query *query = NULL;
    const sxml_status compiled = sxml_xquery_query_create(
        host->allocator,
        &(sxml_xquery_query_configuration){
            .processor = host->processor, .expression_text = query_text, .error_record = &host->error},
        &query);
    if (settings.prepares_only) {
        CALLGRIND_TOGGLE_COLLECT;
        if (settings.dump_stats) {
            CALLGRIND_DUMP_STATS;
        }
        CALLGRIND_STOP_INSTRUMENTATION;
    }
    if (compiled != SXML_STATUS_OK) {
        fail(host, "Could not compile query");
    }
    if (settings.prepares_only) {
        if (fputs("prepared", destination) < 0) {
            fail(NULL, "Could not write result");
        }
        sxml_xquery_query_destroy(query);
        release_file(query_text);
        return;
    }
    const query_run run = {
        .host = host,
        .query = query,
        .request = {.dynamic_context = {.has_context_value = true, .context_value = document},
                    .error_record = &host->error},
        .join = settings.use_arena ? sxml_arena_join_create(host, document) : NULL,
        .evaluation_mode = settings.evaluation_mode};
    for (unsigned long repeat = 0; repeat < settings.warmup_count; repeat += 1) {
        sxml_sequence_release(evaluate(&run, "Warm-up query failed"));
    }
    CALLGRIND_START_INSTRUMENTATION;
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned repeat = 0; repeat < settings.evaluations; ++repeat) {
        sxml_sequence_release(evaluate(&run, "Query failed"));
    }
    CALLGRIND_TOGGLE_COLLECT;
    if (settings.dump_stats) {
        CALLGRIND_DUMP_STATS;
    }
    CALLGRIND_STOP_INSTRUMENTATION;
    const sxml_sequence result = evaluate(&run, "Could not serialize result");
    const sxml_byte_view output =
        sxml_bench_serialize(host, result, sxml_xquery_query_get_serialization_parameters(query));
    if (fwrite(output.bytes, 1, output.byte_count, destination) != output.byte_count) {
        fail(NULL, "Could not write result");
    }
    sxml_sequence_release(result);
    sxml_arena_join_destroy(run.join);
    sxml_xquery_query_destroy(query);
    release_file(query_text);
}

/* Runs each query of the batch manifest at path, dumping statistics after
   each. */
static void run_batch(const comparison *shared, const char *path) {
    comparison batch = *shared;
    batch.settings.dump_stats = true;
    const sxml_byte_view contents = read_file(path);
    char *line = (char *)contents.bytes;
    const char *end = line + contents.byte_count;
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
        run_query(&batch, (query_job){.path = line, .destination = destination});
        if (fclose(destination) != 0) {
            fail(NULL, "Could not close batch result file");
        }
        line = newline + 1;
    }
    release_file(contents);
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
    arena_join_mode evaluation_mode = SXML_ARENA_JOIN_FRESH;
    const bool context_is_query = argc == 5 && strcmp(argv[4], "xquery-context") == 0;
    if (argc == 5 && !context_is_query) {
        const struct {
            const char *name;
            arena_join_mode mode;
        } modes[] = {
            {"arena-fresh", SXML_ARENA_JOIN_FRESH},
            {"arena-reuse", SXML_ARENA_JOIN_REUSE},
            {"arena-project", SXML_ARENA_JOIN_PROJECT},
            {"arena-group-counts", SXML_ARENA_GROUP_COUNTS},
            {"arena-group-items", SXML_ARENA_GROUP_ITEMS},
            {"arena-extract-late", SXML_ARENA_EXTRACT_LATE},
            {"arena-extract-eager", SXML_ARENA_EXTRACT_EAGER},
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
    bench run;
    sxml_bench_create(&run, (bench_configuration){.maximum_evaluation_step_count = maximum_steps});
    bench *host = &run;
    sxml_sequence document;
    if (context_is_query) {
        sxml_xquery_query *setup = NULL;
        if (sxml_xquery_query_create(
                host->allocator,
                &(sxml_xquery_query_configuration){
                    .processor = host->processor, .expression_text = input, .error_record = &host->error},
                &setup) != SXML_STATUS_OK) {
            fail(host, "Could not compile context query");
        }
        const sxml_status status = sxml_xquery_query_evaluate(
            setup, &(sxml_xquery_evaluation_request){.error_record = &host->error}, &document);
        sxml_xquery_query_destroy(setup);
        if (status != SXML_STATUS_OK) {
            fail(host, "Could not create context item");
        }
    } else {
        if (measures_load) {
            CALLGRIND_START_INSTRUMENTATION;
            CALLGRIND_TOGGLE_COLLECT;
        }
        sxml_item node;
        const sxml_status status = sxml_processor_parse_document(
            host->processor,
            &(sxml_xml_parse_request){.input = input, .diagnostic = &host->error.diagnostic}, &node);
        if (measures_load) {
            CALLGRIND_TOGGLE_COLLECT;
            if (batch_costs) {
                CALLGRIND_DUMP_STATS;
            }
            CALLGRIND_STOP_INSTRUMENTATION;
        }
        if (status != SXML_STATUS_OK) {
            fail(host, "Could not create context item");
        }
        document = sxml_sequence_from_item(node);
    }
    if (loads_only) {
        sxml_sequence_release(document);
        if (sxml_bench_destroy(host) != 0) {
            fail(NULL, "Processor leaked allocations");
        }
        release_file(input);
        return fputs("loaded", stdout) < 0 ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    const evaluation_settings settings = {
        .warmup_count = warmup_count, .evaluations = evaluations, .evaluation_mode = evaluation_mode,
        .use_arena = argc == 5 && !context_is_query, .prepares_only = prepares_only};
    const comparison shared = {.host = host, .document = document, .settings = settings};
    if (batch) {
        run_batch(&shared, argv[1]);
    } else {
        run_query(&shared, (query_job){.path = argv[1], .destination = stdout});
    }
    sxml_sequence_release(document);
    if (sxml_bench_destroy(host) != 0) {
        fail(NULL, "Processor leaked allocations");
    }
    release_file(input);
    return EXIT_SUCCESS;
}
