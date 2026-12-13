/* POSIX fixes the name of its feature-test macro. */
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming) */
#include "bench.h"
#include "sxml/storage.h"
#include "sxml/xquery.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct file_source {
    int fd;
    const uint8_t *mapped;
    size_t byte_count;
} file_source;

static sxml_status read_position(void *state, sxml_storage_read_request request,
                                  sxml_storage_read_reply *reply) {
    const file_source *file = state;
    ssize_t count;
    do {
        count = pread(file->fd, request.destination.bytes, request.destination.byte_count,
                      (off_t)request.offset);
    } while (count < 0 && errno == EINTR);
    if (count < 0) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    reply->byte_count = (size_t)count;
    return SXML_STATUS_OK;
}

static sxml_status borrow(void *state, sxml_storage_range range, sxml_storage_loan *loan) {
    const file_source *file = state;
    if (file->mapped != NULL) {
        loan->bytes = (sxml_byte_view){.bytes = file->mapped + range.offset, .byte_count = range.byte_count};
    }
    return SXML_STATUS_OK;
}

static void return_loan(void *state, sxml_storage_loan loan) {
    (void)state;
    (void)loan;
}

typedef struct file_stage {
    int fd;
    const char *path;
    const char *temporary;
} file_stage;

static sxml_status append(void *state, sxml_byte_view bytes) {
    const file_stage *stage = state;
    size_t done = 0;
    while (done < bytes.byte_count) {
        const ssize_t count = write(stage->fd, bytes.bytes + done, bytes.byte_count - done);
        if (count > 0) {
            done += (size_t)count;
        } else if (count == 0 || errno != EINTR) {
            return SXML_STATUS_INPUT_OUTPUT_FAILED;
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status publish(void *state, sxml_storage_publish_request request,
                           sxml_storage_publication *outcome) {
    const file_stage *stage = state;
    if (request.expected_generation != 0) {
        *outcome = SXML_STORAGE_CONFLICT;
        return SXML_STATUS_OK;
    }
    if (link(stage->temporary, stage->path) == 0) {
        *outcome = SXML_STORAGE_PUBLISHED;
        return SXML_STATUS_OK;
    }
    *outcome = errno == EEXIST ? SXML_STORAGE_CONFLICT : SXML_STORAGE_NOT_PUBLISHED;
    return *outcome == SXML_STORAGE_CONFLICT ? SXML_STATUS_OK : SXML_STATUS_INPUT_OUTPUT_FAILED;
}

static void close_stage(void *state, sxml_storage_publication outcome) {
    (void)outcome;
    const file_stage *stage = state;
    (void)close(stage->fd);
    (void)unlink(stage->temporary);
}

static void require_status(sxml_status status) {
    if (status != SXML_STATUS_OK) {
        const sxml_byte_view name = sxml_status_name(status);
        (void)fprintf(stderr, "%.*s\n", (int)name.byte_count, name.bytes);
        exit(EXIT_FAILURE);
    }
}

static void write_snapshot(sxml_sequence ids, const char *path) {
    char temporary[4096];
    const int size = snprintf(temporary, sizeof temporary, "%s.stage-XXXXXX", path);
    if (size < 0 || size >= (int)sizeof temporary) fail("Snapshot path is too long");
    file_stage stage = {.fd = mkstemp(temporary), .path = path, .temporary = temporary};
    if (stage.fd < 0) fail("Could not stage snapshot");
    static const sxml_storage_sink_operations operations = {
        .append = append, .publish = publish, .close = close_stage,
    };
    sxml_storage_writer *writer = NULL;
    const sxml_status create = sxml_storage_writer_create(sxml_default_allocator(),
        &(sxml_storage_writer_configuration){
            .sink = {.state = &stage, .operations = &operations}, .maximum_bytes = UINT64_MAX},
        &writer);
    if (create != SXML_STATUS_OK) {
        close_stage(&stage, SXML_STORAGE_NOT_PUBLISHED);
        require_status(create);
    }
    sxml_status status = sxml_storage_write_integers(ids, sxml_storage_writer_output(writer), NULL);
    sxml_storage_publication outcome = SXML_STORAGE_NOT_PUBLISHED;
    if (status == SXML_STATUS_OK) {
        status = sxml_storage_writer_publish(writer,
            (sxml_storage_publish_request){.new_generation = 2}, &outcome);
    }
    sxml_storage_writer_destroy(writer);
    require_status(status);
    if (outcome != SXML_STORAGE_PUBLISHED) fail("Snapshot destination already exists");
}

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) fail("Usage: column-query IMAGE OFFSET buffered|mapped [PUBLISH-TO]");
    file_source file = {.fd = open(argv[1], O_RDONLY)};
    struct stat status;
    if (file.fd < 0 || fstat(file.fd, &status) != 0 || status.st_size <= 0 ||
        (uintmax_t)status.st_size > SIZE_MAX) fail("Invalid snapshot");
    file.byte_count = (size_t)status.st_size;
    char *end = NULL;
    const uintmax_t offset = strtoumax(argv[2], &end, 10);
    if (argv[2] == end || *end != '\0' || offset > file.byte_count) fail("Invalid section offset");
    if (strcmp(argv[3], "mapped") == 0) {
        const void *mapping = mmap(NULL, file.byte_count, PROT_READ, MAP_PRIVATE, file.fd, 0);
        if (mapping == MAP_FAILED) fail("Could not map snapshot");
        file.mapped = mapping;
    } else if (strcmp(argv[3], "buffered") != 0) {
        fail("Expected buffered or mapped");
    }
    static const sxml_storage_source_operations operations = {
        .read = read_position, .borrow = borrow, .return_loan = return_loan,
    };
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = NULL;
    require_status(sxml_processor_create(allocator, &(sxml_processor_configuration){
        .allocator = allocator, .limits = {.maximum_evaluation_step_count = UINT64_MAX}}, &processor));
    uint64_t start = now_ns();
    sxml_storage_integer_import *import = NULL;
    require_status(sxml_storage_integer_import_create(allocator,
        &(sxml_storage_integer_import_configuration){
            .heap = sxml_processor_get_item_heap(processor),
            .source = {.state = &file, .operations = &operations, .generation = 1,
                .byte_count = file.byte_count},
            .range = {.offset = offset, .byte_count = file.byte_count - (size_t)offset},
            .window_bytes = 1048576},
        &import));
    sxml_storage_integer_result input;
    require_status(sxml_storage_integer_import_poll(import, &input));
    if (!input.is_ready) fail("Native adapter should complete synchronously");
    sxml_storage_integer_import_destroy(import);
    if (file.mapped != NULL) (void)munmap((void *)file.mapped, file.byte_count);
    (void)close(file.fd);
    sample((bench_sample){.name = "column", .phase = "load", .run = 0, .elapsed_nanoseconds = now_ns() - start});
    if (argc == 5) {
        start = now_ns();
        write_snapshot(input.sequence, argv[4]);
        sample((bench_sample){.name = "column", .phase = "publish", .run = 0, .elapsed_nanoseconds = now_ns() - start});
    }
    sxml_name_identifier variable;
    require_status(sxml_name_pool_intern_name(sxml_processor_get_name_pool(processor),
        &(sxml_name_request){.local_name = SXML_BYTE_VIEW_FROM_LITERAL("values")}, &variable));
    const sxml_variable_binding binding = {.variable_name = variable, .value = input.sequence};
    const sxml_xquery_evaluation_request evaluate = {.dynamic_context = {
        .variable_bindings = {.variable_bindings = &binding, .variable_binding_count = 1}}};
    sxml_xquery_query *query = NULL;
    require_status(sxml_xquery_query_create(allocator, &(sxml_xquery_query_configuration){
        .processor = processor, .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
            "declare variable $values as xs:integer* external; count($values[. mod 97 = 0])")}, &query));
    for (int repeat = -3; repeat < 7; ++repeat) {
        start = now_ns();
        sxml_sequence result;
        require_status(sxml_xquery_query_evaluate(query, &evaluate, &result));
        sxml_item item;
        require_status(sxml_sequence_get_item(result, (sxml_item_request){0}, &item));
        sxml_atomic_datum answer;
        require_status(sxml_atomic_item_get_datum(item, &answer));
        if (answer.datum_kind != SXML_DATUM_KIND_INTEGER) fail("Expected integer count");
        sxml_sequence_release(result);
        sample((bench_sample){.name = "id-scan", .phase = repeat < 0 ? "warmup" : "hot", .run = repeat, .elapsed_nanoseconds = now_ns() - start});
        (void)printf("answer\t%" PRId64 "\n", answer.datum_details.integer);
    }
    sxml_xquery_query_destroy(query);
    sxml_sequence_release(input.sequence);
    sxml_processor_destroy(processor);
    return 0;
}
