/*
 * What the instruction benchmarks own to call core: a counting allocator
 * (so that a benchmark can check that nothing leaked), a processor with
 * every optional feature, an output buffer for serialized checks, and one
 * error record. Each benchmark calls core's public API itself.
 */
#pragma once

#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/xdm.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TEXT(value) ((sxml_byte_view)SXML_BYTE_VIEW_INITIALIZER(value))

typedef struct bench {
    sxml_counting_allocator *counting_allocator;
    sxml_allocator allocator;
    sxml_processor *processor;
    sxml_item_heap *heap;
    sxml_name_pool *names;
    sxml_output_buffer *output;
    sxml_error_record error;
} bench;

/* What a processor reads besides its features: its resolver, none when
   its operations are NULL. */
typedef struct bench_configuration {
    sxml_resource_resolver resource_resolver;
    /* 0 for core's default. */
    uint64_t maximum_evaluation_step_count;
} bench_configuration;

/* Creates run's allocator, processor and output buffer; exits on failure. */
void sxml_bench_create(bench *run, bench_configuration configuration);

/* Destroys them; returns the allocations still live. */
uint64_t sxml_bench_destroy(bench *run);

/* Prints description and run's last error (run may be NULL), and exits. */
_Noreturn void sxml_bench_fail(const bench *run, const char *description);

/* Exits through sxml_bench_fail unless status is SXML_STATUS_OK. */
void sxml_bench_check(const bench *run, sxml_status status, const char *description);

/* The name local_name (no namespace) in run's name pool. */
sxml_name_identifier sxml_bench_name(bench *run, sxml_byte_view local_name);

/* An xs:string item holding text, owned; exits on failure. */
sxml_sequence sxml_bench_string(bench *run, sxml_byte_view text);

/* Serializes value with parameters into run's output buffer and returns
   its bytes, valid until the next serialization; exits on failure. */
sxml_byte_view sxml_bench_serialize(bench *run, sxml_sequence value,
                                    sxml_serialization_parameters parameters);

/* byte_count bytes from allocator, aligned for any object; exits on
   failure. Release them with sxml_allocator_release on allocator. */
void *sxml_bench_allocate(sxml_allocator allocator, size_t byte_count);

/* A graph control workload over an adjacency array: the workload name
   that picks the control, the measured repeats, and the checksum each
   must give. */
typedef struct bench_graph_workload {
    sxml_sequence edges;
    const char *mode;
    unsigned repeats;
    uint64_t expected_checksum;
} bench_graph_workload;

/* Measures the graph control workload with host's processor. */
void sxml_bench_measure_graph_control(bench *host, const bench_graph_workload *workload);

/* An XML control workload over a document: whether the audit reads
   attribute values as text, and the measured repeats. */
typedef struct bench_xml_workload {
    sxml_sequence document;
    bool uses_attribute_text;
    unsigned repeats;
} bench_xml_workload;

/* Measures the XML control workload with host's processor. */
void sxml_bench_measure_xml_control(bench *host, const bench_xml_workload *workload);
