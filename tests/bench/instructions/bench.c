#include "bench.h"

#include "sxml/name.h"

#include <stdalign.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

enum { SXML_BENCH_MAXIMUM_EXPANSION_BYTE_COUNT = 4 * 1024 * 1024 };

void sxml_bench_create(bench *run, bench_configuration configuration) {
    *run = (bench){0};
    const sxml_allocator backing = sxml_default_allocator();
    sxml_bench_check(NULL,
                     sxml_counting_allocator_create(
                         backing,
                         &(sxml_counting_allocator_configuration){.backing_allocator = backing},
                         &run->counting_allocator),
                     "Could not create the allocator");
    run->allocator = sxml_counting_allocator_as_allocator(run->counting_allocator);
    sxml_bench_check(NULL,
                     sxml_processor_create(
                         run->allocator,
                         &(sxml_processor_configuration){
                             .allocator = run->allocator,
                             .limits = {.xml_limits = {.maximum_entity_expansion_byte_count =
                                                           SXML_BENCH_MAXIMUM_EXPANSION_BYTE_COUNT},
                                        .maximum_evaluation_step_count =
                                            configuration.maximum_evaluation_step_count},
                             .resource_resolver = configuration.resource_resolver,
                             .clock = sxml_system_clock(),
                             .optional_features = sxml_all_optional_features()},
                         &run->processor),
                     "Could not create processor");
    run->heap = sxml_processor_get_item_heap(run->processor);
    run->names = sxml_processor_get_name_pool(run->processor);
    sxml_bench_check(
        NULL,
        sxml_output_buffer_create(run->allocator,
                                  &(sxml_output_buffer_configuration){.allocator = run->allocator},
                                  &run->output),
        "Could not create the output buffer");
}

uint64_t sxml_bench_destroy(bench *run) {
    sxml_item_heap_clear_raised_error(run->heap);
    sxml_output_buffer_destroy(run->output);
    sxml_processor_destroy(run->processor);
    const uint64_t leaked =
        sxml_counting_allocator_read_counts(run->counting_allocator).live_allocation_count;
    sxml_counting_allocator_destroy(run->counting_allocator);
    *run = (bench){0};
    return leaked;
}

_Noreturn void sxml_bench_fail(const bench *run, const char *description) {
    (void)fprintf(stderr, "%s", description);
    if (run != NULL && run->error.diagnostic.description.byte_count != 0) {
        (void)fprintf(stderr, ": %.*s", (int)run->error.diagnostic.description.byte_count,
                      (const char *)run->error.diagnostic.description.bytes);
    }
    (void)fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

void sxml_bench_check(const bench *run, sxml_status status, const char *description) {
    if (status != SXML_STATUS_OK) {
        sxml_bench_fail(run, description);
    }
}

sxml_name_identifier sxml_bench_name(bench *run, sxml_byte_view local_name) {
    sxml_name_identifier name = {0};
    sxml_bench_check(run,
                     sxml_name_pool_intern_name(
                         run->names, &(sxml_name_request){.local_name = local_name}, &name),
                     "Could not intern a variable name");
    return name;
}

sxml_sequence sxml_bench_string(bench *run, sxml_byte_view text) {
    sxml_string string;
    sxml_bench_check(run, sxml_string_from_utf8(text, &string), "Could not make a string");
    sxml_item item;
    sxml_bench_check(
        run,
        sxml_atomic_item_make(
            run->heap,
            &(sxml_atomic_item_request){
                .type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING, .datum_details.string = string}},
            &item),
        "Could not make a string item");
    return sxml_sequence_from_item(item);
}

sxml_byte_view sxml_bench_serialize(bench *run, sxml_sequence value,
                                    sxml_serialization_parameters parameters) {
    sxml_output_buffer_clear(run->output);
    sxml_bench_check(run,
                     sxml_serialize_sequence(
                         run->heap,
                         &(sxml_serialization_request){.value = value,
                                                       .serialization_parameters = parameters,
                                                       .error_record = &run->error},
                         sxml_output_buffer_as_output_stream(run->output)),
                     "Could not serialize a result");
    return sxml_output_buffer_get_bytes(run->output);
}

void *sxml_bench_allocate(sxml_allocator allocator, size_t byte_count) {
    void *memory = NULL;
    sxml_bench_check(
        NULL,
        sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = byte_count, .alignment = alignof(max_align_t)},
            &memory),
        "Could not allocate memory");
    return memory;
}
