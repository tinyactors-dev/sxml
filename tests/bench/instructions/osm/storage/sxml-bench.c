/* POSIX fixes the name of its feature-test macro. */
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming) */
#include "bench.h"
#include "native.h"
#include "sxml/xquery.h"
#include "sxml/schema.h"

#include <string.h>

static void check(sxml_status status, sxml_error_record error) {
    if (status != SXML_STATUS_OK) {
        (void)fprintf(stderr, "SXML error %u: %.*s\n", status, (int)error.diagnostic.description.byte_count,
                error.diagnostic.description.bytes ? (const char *)error.diagnostic.description.bytes : "");
        exit(EXIT_FAILURE);
    }
}

/* The bytes of the file at path, from the default allocator; release
   them with release_file. */
static sxml_byte_view read_file(const char *path) {
    FILE *source = fopen(path, "rb");
    if (!source || fseek(source, 0, SEEK_END)) fail(path);
    const long length = ftell(source);
    if (length <= 0 || fseek(source, 0, SEEK_SET)) fail(path);
    void *memory = NULL;
    if (sxml_allocator_allocate(sxml_default_allocator(),
                                (sxml_allocation_request){.byte_count = (size_t)length, .alignment = 1},
                                &memory) != SXML_STATUS_OK ||
        fread(memory, 1, (size_t)length, source) != (size_t)length) {
        fail(path);
    }
    (void)fclose(source);
    return (sxml_byte_view){memory, (size_t)length};
}

static void release_file(sxml_byte_view contents) {
    sxml_allocator_release(sxml_default_allocator(), (void *)contents.bytes);
}

static sxml_byte_view view(const char *text) {
    return (sxml_byte_view){(const uint8_t *)text, strlen(text)};
}

/* What every query of a run shares: the processor and document, where the
   results go and the queries come from, and the warm-up and measured runs. */
typedef struct query_runs {
    sxml_processor *processor;
    sxml_item document;
    const char *directory;
    const char *source_directory;
    int warmup;
    int count;
} query_runs;

static void run(const query_runs *runs, const char *name) {
    sxml_processor *processor = runs->processor;
    const sxml_item document = runs->document;
    const char *directory = runs->directory;
    const int warmup = runs->warmup;
    const int count = runs->count;
    char path[4096];
    (void)snprintf(path, sizeof path, "%s/%s.xq", runs->source_directory, name);
    const sxml_byte_view source = read_file(path);
    sxml_error_record error = {0};
    sxml_xquery_query *query = NULL;
    const uint64_t prepare_begin = now_ns();
    sxml_status status = sxml_xquery_query_create(sxml_default_allocator(),
        &(sxml_xquery_query_configuration){.processor = processor, .expression_text = source,
                                         .source_name = view(name), .error_record = &error}, &query);
    check(status, error);
    sample((bench_sample){.name = name, .phase = "prepare", .run = 0, .elapsed_nanoseconds = now_ns() - prepare_begin});
    release_file(source);
    (void)snprintf(path, sizeof path, "%s/%s.sxml.txt", directory, name);
    FILE *output = fopen(path, "w");
    if (!output) fail(path);
    FILE *ids = NULL;
    sxml_variable_binding binding = {0};
    sxml_xquery_evaluation_request request = {
        .dynamic_context = {.has_context_value = true, .context_value = sxml_sequence_from_item(document)},
        .error_record = &error};
    if (strcmp(name, "lookup") == 0) {
        (void)snprintf(path, sizeof path, "%s/ids.txt", directory);
        ids = fopen(path, "r");
        if (!ids) fail(path);
        status = sxml_name_pool_intern_name(sxml_processor_get_name_pool(processor),
            &(sxml_name_request){.local_name = view("id")}, &binding.variable_name);
        check(status, error);
        request.dynamic_context.variable_bindings = (sxml_variable_binding_view){&binding, 1};
    }
    for (int repeat = -warmup; repeat < count; ++repeat) {
        char node_id[32];
        if (ids && fscanf(ids, "%31s", node_id) != 1) fail("Missing test ID");
        const uint64_t start = now_ns();
        sxml_item parameter = {0};
        if (ids) {
            sxml_string text;
            status = sxml_string_from_utf8(view(node_id), &text);
            check(status, error);
            status = sxml_atomic_item_make(sxml_processor_get_item_heap(processor),
                &(sxml_atomic_item_request){.type = {SXML_TYPE_XS_STRING}, .datum = {
                    .datum_kind = SXML_DATUM_KIND_STRING, .datum_details.string = text}}, &parameter);
            check(status, error);
            binding.value = sxml_sequence_from_item(parameter);
        }
        sxml_sequence result;
        status = sxml_xquery_query_evaluate(query, &request, &result);
        check(status, error);
        sxml_item item;
        status = sxml_sequence_get_item(result, (sxml_item_request){.item_index = 0}, &item);
        check(status, error);
        sxml_atomic_datum answer;
        status = sxml_atomic_item_get_datum(item, &answer);
        check(status, error);
        if (answer.datum_kind != SXML_DATUM_KIND_STRING) fail("Expected string result");
        const sxml_byte_view bytes = answer.datum_details.string.utf8;
        char saved[4096];
        if (bytes.byte_count >= sizeof saved) fail("Result is too long");
        if (bytes.byte_count) memcpy(saved, bytes.bytes, bytes.byte_count);
        saved[bytes.byte_count] = '\0';
        sxml_sequence_release(result);
        if (ids) sxml_item_release(parameter);
        const uint64_t elapsed = now_ns() - start;
        if (repeat >= 0) (void)fprintf(output, "%s\n", saved);
        sample((bench_sample){.name = name, .phase = repeat < 0 ? "warmup" : "hot", .run = repeat, .elapsed_nanoseconds = elapsed});
    }
    if (ids) (void)fclose(ids);
    (void)fclose(output);
    sxml_xquery_query_destroy(query);
}

static sxml_item parse_validated(sxml_processor *processor, sxml_byte_view input, const char *path) {
    const sxml_allocator allocator = sxml_default_allocator();
    const sxml_byte_view schema_text = read_file(path);
    sxml_error_record error = {0};
    sxml_schema *schema = NULL;
    const sxml_schema_document source = {.document_source = SXML_SCHEMA_DOCUMENT_SOURCE_TEXT,
        .document_text = schema_text};
    sxml_status status = sxml_schema_create(allocator, &(sxml_schema_configuration){
        .processor = processor, .schema_documents = {.schema_documents = &source, .schema_document_count = 1},
        .error_record = &error}, &schema);
    check(status, error);
    release_file(schema_text);
    sxml_arena_tree *arena = NULL;
    status = sxml_arena_tree_create(allocator, &(sxml_arena_tree_configuration){
        .allocator = allocator, .item_heap = sxml_processor_get_item_heap(processor),
        .is_destroyed_when_unreferenced = true}, &arena);
    check(status, error);
    sxml_schema_validator *validator = NULL;
    status = sxml_schema_validator_create(allocator, &(sxml_schema_validator_configuration){
        .schema = schema, .validation_mode = SXML_VALIDATION_MODE_STRICT,
        .result_builder = sxml_arena_tree_as_tree_builder(arena), .error_record = &error}, &validator);
    check(status, error);
    sxml_xml_parser *parser = NULL;
    status = sxml_xml_parser_create(allocator, &(sxml_xml_parser_configuration){
        .allocator = allocator, .name_pool = sxml_processor_get_name_pool(processor)}, &parser);
    check(status, error);
    status = sxml_xml_parser_parse(parser, &(sxml_xml_parse_request){.input = input,
#ifdef BENCH_DIRECT_READER
        .uses_direct_reader = true,
#endif
        }, sxml_schema_validator_as_tree_builder(validator));
    check(status, error);
    sxml_validation_outcome outcome;
    status = sxml_schema_validator_get_outcome(validator, &outcome);
    check(status, error);
    if (outcome.validity != SXML_VALIDITY_VALID) fail("Input failed XSD validation");
    sxml_xml_parser_destroy(parser);
    sxml_schema_validator_destroy(validator);
    sxml_schema_destroy(schema);
    sxml_tree *tree = NULL;
    status = sxml_arena_tree_finish(arena, &tree);
    check(status, error);
    const sxml_item document = sxml_node_item_make((sxml_node_reference){.tree = tree});
    sxml_tree_release(tree);
    return document;
}

int main(int argc, char **argv) {
    if (argc != 6) fail("Usage: sxml-bench OSM RESULTS QUERIES WARMUP RUNS");
    const sxml_allocator allocator = sxml_default_allocator();
    const uint64_t begin = now_ns();
    const sxml_byte_view bytes = read_file(argv[1]);
    const char *scratch = getenv("SXML_BENCH_SCRATCH");
    native_document_store store = {.directory = scratch, .maximum_bytes = SIZE_MAX};
    const sxml_allocator document_allocator = scratch == NULL ? (sxml_allocator){0} :
        native_document_allocator(&store);
    if (scratch != NULL && sxml_allocator_is_null(document_allocator)) fail("Scratch mapping is unavailable");
    sxml_processor *processor = NULL;
    check(sxml_processor_create(allocator, &(sxml_processor_configuration){
        .allocator = allocator,
        .document_allocator = document_allocator,
        .source_location_policy = SXML_SOURCE_LOCATION_POLICY_NEVER,
        .limits = {.maximum_evaluation_step_count = UINT64_MAX,
                   .xml_limits = {.maximum_entity_expansion_byte_count = 4194304}}},
        &processor), (sxml_error_record){0});
    sxml_item document;
    const char *xsd = getenv("SXML_BENCH_XSD");
    if (xsd != NULL) {
        document = parse_validated(processor, bytes, xsd);
    } else {
        check(sxml_processor_parse_document(processor,
        &(sxml_xml_parse_request){.input = bytes,
#ifdef BENCH_DIRECT_READER
                                  .uses_direct_reader = true,
#endif
                                  }, &document),
        (sxml_error_record){0});
    }
    release_file(bytes);
    sample((bench_sample){.name = "setup", .phase = "import", .run = 0, .elapsed_nanoseconds = now_ns() - begin});
    sample_memory("import");
    const char *const queries[] = {"inventory", "highway-classes", "resolve-way-nodes", "id-scan", "lookup"};
    const char *only = getenv("SXML_BENCH_QUERY");
    const query_runs runs = {.processor = processor,
                             .document = document,
                             .directory = argv[2],
                             .source_directory = argv[3],
                             .warmup = count_argument(argv[4]),
                             .count = count_argument(argv[5])};
    for (size_t query_index = 0; query_index < sizeof queries / sizeof queries[0]; ++query_index) {
        if (only == NULL || strcmp(queries[query_index], only) == 0) {
            run(&runs, queries[query_index]);
        }
    }
    sxml_item_release(document);
    sxml_processor_destroy(processor);
    if (store.allocations != NULL) fail("Mapped allocations leaked");
    if (scratch != NULL) (void)fprintf(stderr, "Peak mapped bytes: %zu\n", store.peak_byte_count);
    sample_memory("exit");
    return 0;
}
