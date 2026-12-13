/*
 * Streaming DEFLATE (sxml_inflater / sxml_deflater) and RFC 1952 gzip
 * (sxml_gzip_writer / sxml_gzip_reader / sxml_auto_gzip_reader) tests
 * (docs/BUNDLES.md).
 */
#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "deflate_internal.h"
#include "gzip_internal.h"
#include "sxml/memory.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "test_runner.h"

/* byte_count bytes from allocator, or NULL when byte_count is 0 or the
   allocation fails. Release them with sxml_allocator_release. */
static uint8_t *allocate_bytes(sxml_allocator allocator, size_t byte_count) {
    void *memory = NULL;
    if (byte_count == 0 ||
        sxml_allocator_allocate(allocator,
                                (sxml_allocation_request){.byte_count = byte_count, .alignment = 1},
                                &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    return memory;
}

typedef struct chunked_reader {
    sxml_byte_view view;
    size_t offset;
    size_t max_chunk;
    size_t total_reads;
} chunked_reader;

static sxml_status chunked_reader_read(void *state, sxml_memory_view buffer,
                                       sxml_byte_reading *reading) {
    chunked_reader *reader = state;
    reader->total_reads += 1;
    if (reader->offset >= reader->view.byte_count) {
        reading->byte_count = 0;
        reading->is_end = true;
        return SXML_STATUS_OK;
    }
    size_t limit = reader->view.byte_count - reader->offset;
    if (limit > buffer.byte_count) {
        limit = buffer.byte_count;
    }
    if (reader->max_chunk > 0 && limit > reader->max_chunk) {
        limit = reader->max_chunk;
    }
    memcpy(buffer.bytes, reader->view.bytes + reader->offset, limit);
    reader->offset += limit;
    reading->byte_count = limit;
    reading->is_end = reader->offset >= reader->view.byte_count;
    return SXML_STATUS_OK;
}

static const sxml_byte_reader_operations chunked_reader_operations = {
    .read = chunked_reader_read,
};

static sxml_output_buffer *make_buffer(sxml_test_state *state, sxml_allocator allocator) {
    sxml_output_buffer *buffer = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_output_buffer_create(
                         allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
                         &buffer) == SXML_STATUS_OK);
    return buffer;
}

static sxml_status read_all_from_reader(sxml_byte_reader reader, size_t read_chunk,
                                        sxml_output_buffer *output) {
    uint8_t scratch[4096];
    const size_t step = read_chunk > 0 && read_chunk < sizeof scratch ? read_chunk : sizeof scratch;
    const sxml_output_stream sink = sxml_output_buffer_as_output_stream(output);
    for (;;) {
        sxml_byte_reading reading = {0};
        sxml_status status = reader.operations->read(
            reader.state, (sxml_memory_view){.bytes = scratch, .byte_count = step}, &reading);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (reading.byte_count > 0) {
            status = sxml_output_stream_write(
                sink, (sxml_byte_view){.bytes = scratch, .byte_count = reading.byte_count});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        if (reading.is_end) {
            return SXML_STATUS_OK;
        }
    }
}

static void fill_deterministic_payload(uint8_t *bytes, size_t byte_count) {
    /* Mix compressible repeated phrases and pseudo-random segments across >32 KiB. */
    static const char phrase[] = "<order id=\"ORD-42\"><item sku=\"SKU-1\" qty=\"3\" price=\"12.50\"/></order>\n";
    const size_t phrase_count = sizeof(phrase) - 1U;
    uint32_t seed = 0x12345678U;
    for (size_t index = 0; index < byte_count; index += 1) {
        if ((index / 8192U) % 3U == 1U) {
            seed = seed * 1664525U + 1013904223U;
            bytes[index] = (uint8_t)(seed >> 24U);
        } else {
            bytes[index] = (uint8_t)phrase[index % phrase_count];
        }
    }
}

static void test_incremental_deflate_and_inflate(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    const size_t sizes[] = {0, 1, 17, 4096, 32768, 65536, 140000};
    const size_t write_chunks[] = {1, 7, 13, 257, 4096, 17000, 100000};
    for (size_t case_index = 0; case_index < sizeof(sizes) / sizeof(sizes[0]); case_index += 1) {
        const size_t payload_size = sizes[case_index];
        uint8_t *payload = allocate_bytes(allocator, payload_size);
        SXML_TEST_REQUIRE(state, payload_size == 0 || payload != NULL);
        if (payload_size > 0) {
            fill_deterministic_payload(payload, payload_size);
        }
        sxml_output_buffer *compressed = make_buffer(state, allocator);
        sxml_deflater *deflater = NULL;
        SXML_TEST_EXPECT(state,
                         sxml_deflater_create(
                             &(sxml_deflater_configuration){
                                 .allocator = allocator,
                                 .downstream = sxml_output_buffer_as_output_stream(compressed)},
                             &deflater) == SXML_STATUS_OK);
        const sxml_output_stream deflate_stream = sxml_deflater_as_output_stream(deflater);
        size_t offset = 0;
        const size_t chunk_size = write_chunks[case_index];
        while (offset < payload_size) {
            const size_t remaining = payload_size - offset;
            const size_t step = remaining < chunk_size ? remaining : chunk_size;
            SXML_TEST_EXPECT(state, sxml_output_stream_write(
                                        deflate_stream, (sxml_byte_view){.bytes = payload + offset,
                                                                         .byte_count = step}) ==
                                        SXML_STATUS_OK);
            offset += step;
        }
        SXML_TEST_EXPECT(state, sxml_deflater_finish(deflater) == SXML_STATUS_OK);
        sxml_deflater_destroy(deflater);

        /* Inflate back 1 byte of input & 5 bytes of output at a time for smaller cases,
           and 13-byte chunks for large cases. */
        const sxml_byte_view compressed_view = sxml_output_buffer_get_bytes(compressed);
        sxml_inflater *inflater = NULL;
        SXML_TEST_EXPECT(
            state, sxml_inflater_create(&(sxml_inflater_configuration){.allocator = allocator},
                                        &inflater) == SXML_STATUS_OK);
        sxml_output_buffer *restored = make_buffer(state, allocator);
        const size_t in_step = payload_size <= 4096 ? 1U : 13U;
        const size_t out_step = payload_size <= 4096 ? 5U : 197U;
        uint8_t out_scratch[256];
        size_t in_offset = 0;
        uint32_t finished = 0U;
        while (finished == 0U) {
            const size_t in_rem = compressed_view.byte_count - in_offset;
            const size_t take = in_rem < in_step ? in_rem : in_step;
            sxml_inflate_step_result step_result = {0};
            const sxml_status status = sxml_inflater_step(
                inflater,
                &(sxml_inflate_step_request){
                    .input = {.bytes = compressed_view.bytes + in_offset, .byte_count = take},
                    .output = {.bytes = out_scratch, .byte_count = out_step},
                    .is_end_of_input = (in_offset + take == compressed_view.byte_count) ? 1U : 0U},
                &step_result);
            SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
            if (status != SXML_STATUS_OK) {
                break;
            }
            in_offset += step_result.consumed_byte_count;
            if (step_result.produced_byte_count > 0) {
                SXML_TEST_EXPECT(
                    state, sxml_output_stream_write(
                               sxml_output_buffer_as_output_stream(restored),
                               (sxml_byte_view){.bytes = out_scratch,
                                                .byte_count = step_result.produced_byte_count}) ==
                               SXML_STATUS_OK);
            }
            finished = step_result.is_finished;
        }
        const sxml_byte_view restored_view = sxml_output_buffer_get_bytes(restored);
        SXML_TEST_EXPECT(state, restored_view.byte_count == payload_size);
        if (payload_size > 0 && restored_view.byte_count == payload_size) {
            SXML_TEST_EXPECT(state, memcmp(restored_view.bytes, payload, payload_size) == 0);
        }
        sxml_inflater_destroy(inflater);
        sxml_output_buffer_destroy(restored);
        sxml_output_buffer_destroy(compressed);
        sxml_allocator_release(allocator, payload);
    }
}

static void test_gzip_round_trip_and_concatenated(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    const size_t payload_size = 110000U;
    uint8_t *payload = allocate_bytes(allocator, payload_size);
    SXML_TEST_REQUIRE(state, payload != NULL);
    fill_deterministic_payload(payload, payload_size);

    /* Write two concatenated gzip members (RFC 1952 section 2.2) into one buffer. */
    sxml_output_buffer *archive = make_buffer(state, allocator);
    const size_t split = 45000U;
    for (size_t member_index = 0; member_index < 2U; member_index += 1) {
        sxml_gzip_writer *writer = NULL;
        SXML_TEST_EXPECT(state, sxml_gzip_writer_create(
                                    &(sxml_gzip_writer_configuration){
                                        .allocator = allocator,
                                        .downstream = sxml_output_buffer_as_output_stream(archive)},
                                    &writer) == SXML_STATUS_OK);
        const uint8_t *part_bytes = member_index == 0 ? payload : payload + split;
        const size_t part_count = member_index == 0 ? split : payload_size - split;
        const sxml_output_stream stream = sxml_gzip_writer_as_output_stream(writer);
        SXML_TEST_EXPECT(
            state, sxml_output_stream_write(
                       stream, (sxml_byte_view){.bytes = part_bytes, .byte_count = part_count}) ==
                       SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, sxml_gzip_writer_finish(writer) == SXML_STATUS_OK);
        sxml_gzip_writer_destroy(writer);
    }

    const sxml_byte_view gzip_view = sxml_output_buffer_get_bytes(archive);
    /* Feed 7 bytes at a time through sxml_auto_gzip_reader to prove header,
       cross-chunk DEFLATE trailing bits, CRC-32, ISIZE, and member concatenation. */
    chunked_reader source = {.view = gzip_view, .offset = 0, .max_chunk = 7U};
    sxml_auto_gzip_reader *auto_reader = NULL;
    SXML_TEST_EXPECT(
        state, sxml_auto_gzip_reader_create(
                   &(sxml_auto_gzip_reader_configuration){
                       .allocator = allocator,
                       .upstream = {.state = &source, .operations = &chunked_reader_operations}},
                   &auto_reader) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_auto_gzip_reader_is_gzip(auto_reader));

    sxml_output_buffer *decoded = make_buffer(state, allocator);
    SXML_TEST_EXPECT(state, read_all_from_reader(sxml_auto_gzip_reader_as_byte_reader(auto_reader),
                                                 113U, decoded) == SXML_STATUS_OK);
    const sxml_byte_view decoded_view = sxml_output_buffer_get_bytes(decoded);
    SXML_TEST_EXPECT(state, decoded_view.byte_count == payload_size);
    if (decoded_view.byte_count == payload_size) {
        SXML_TEST_EXPECT(state, memcmp(decoded_view.bytes, payload, payload_size) == 0);
    }
    sxml_auto_gzip_reader_destroy(auto_reader);
    sxml_output_buffer_destroy(decoded);

    /* Early stop: read only 64 bytes from a 110 KiB gzip stream and verify
       upstream was NOT read to the end and zero leaks occur. */
    chunked_reader early_source = {.view = gzip_view, .offset = 0, .max_chunk = 256U};
    sxml_gzip_reader *early_reader = NULL;
    SXML_TEST_EXPECT(state, sxml_gzip_reader_create(
                                &(sxml_gzip_reader_configuration){
                                    .allocator = allocator,
                                    .upstream = {.state = &early_source,
                                                 .operations = &chunked_reader_operations}},
                                &early_reader) == SXML_STATUS_OK);
    uint8_t head_bytes[64];
    sxml_byte_reading head_reading = {0};
    const sxml_byte_reader early_stream = sxml_gzip_reader_as_byte_reader(early_reader);
    SXML_TEST_EXPECT(state, early_stream.operations->read(
                                early_stream.state,
                                (sxml_memory_view){.bytes = head_bytes, .byte_count = 64U},
                                &head_reading) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, head_reading.byte_count == 64U && !head_reading.is_end);
    SXML_TEST_EXPECT(state, memcmp(head_bytes, payload, 64U) == 0);
    SXML_TEST_EXPECT(state, early_source.offset < gzip_view.byte_count);
    sxml_gzip_reader_destroy(early_reader);

    /* Corrupt CRC in trailer -> SXML_STATUS_MALFORMED_INPUT. */
    uint8_t *corrupt = allocate_bytes(allocator, gzip_view.byte_count);
    SXML_TEST_REQUIRE(state, corrupt != NULL);
    memcpy(corrupt, gzip_view.bytes, gzip_view.byte_count);
    corrupt[gzip_view.byte_count - 6U] ^= 0xFFU;
    sxml_byte_view_reader corrupt_source = {
        .view = {.bytes = corrupt, .byte_count = gzip_view.byte_count}, .offset = 0};
    sxml_gzip_reader *corrupt_reader = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_gzip_reader_create(
                         &(sxml_gzip_reader_configuration){
                             .allocator = allocator,
                             .upstream = sxml_byte_view_reader_as_byte_reader(&corrupt_source)},
                         &corrupt_reader) == SXML_STATUS_OK);
    sxml_output_buffer *corrupt_out = make_buffer(state, allocator);
    SXML_TEST_EXPECT(state, read_all_from_reader(sxml_gzip_reader_as_byte_reader(corrupt_reader),
                                                 512U, corrupt_out) == SXML_STATUS_MALFORMED_INPUT);
    sxml_gzip_reader_destroy(corrupt_reader);
    sxml_output_buffer_destroy(corrupt_out);
    sxml_allocator_release(allocator, corrupt);

    /* Auto-reader passthrough for plain (non-gzip) bytes. */
    const char *plain = "plain uncompressed tar-like content";
    sxml_byte_view_reader plain_source = {
        .view = {.bytes = (const uint8_t *)plain, .byte_count = strlen(plain)}, .offset = 0};
    sxml_auto_gzip_reader *plain_auto = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_auto_gzip_reader_create(
                         &(sxml_auto_gzip_reader_configuration){
                             .allocator = allocator,
                             .upstream = sxml_byte_view_reader_as_byte_reader(&plain_source)},
                         &plain_auto) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, !sxml_auto_gzip_reader_is_gzip(plain_auto));
    sxml_output_buffer *plain_out = make_buffer(state, allocator);
    SXML_TEST_EXPECT(state, read_all_from_reader(sxml_auto_gzip_reader_as_byte_reader(plain_auto),
                                                 3U, plain_out) == SXML_STATUS_OK);
    const sxml_byte_view plain_view = sxml_output_buffer_get_bytes(plain_out);
    SXML_TEST_EXPECT(state, plain_view.byte_count == strlen(plain) &&
                                memcmp(plain_view.bytes, plain, strlen(plain)) == 0);
    sxml_auto_gzip_reader_destroy(plain_auto);
    sxml_output_buffer_destroy(plain_out);

    sxml_output_buffer_destroy(archive);
    sxml_allocator_release(allocator, payload);
}

static void test_gzip_optional_header_flags(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    const char *body = "hello from optional gzip header flags";
    const sxml_byte_view body_view = {.bytes = (const uint8_t *)body, .byte_count = strlen(body)};
    sxml_memory_view raw_deflate = {0};
    SXML_TEST_EXPECT(
        state, sxml_deflate(&(sxml_deflate_request){.input = body_view, .allocator = allocator},
                            &raw_deflate) == SXML_STATUS_OK);

    /* Build RFC 1952 header with FEXTRA + FNAME + FCOMMENT + FHCRC. */
    sxml_output_buffer *packet = make_buffer(state, allocator);
    const sxml_output_stream sink = sxml_output_buffer_as_output_stream(packet);
    const uint8_t fixed[10] = {0x1FU, 0x8BU, 8U, 0x02U | 0x04U | 0x08U | 0x10U,
                               0U,    0U,    0U, 0U,
                               0U,    255U};
    const uint8_t extra[5] = {3U, 0U, 'A', 'B', 'C'};
    const char fname[] = "bundle.tar";
    const char fcomment[] = "sxml test";
    SXML_TEST_EXPECT(state, sxml_output_stream_write(sink, (sxml_byte_view){fixed, sizeof fixed}) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_output_stream_write(sink, (sxml_byte_view){extra, sizeof extra}) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_output_stream_write(
                                sink, (sxml_byte_view){(const uint8_t *)fname, sizeof fname}) ==
                                SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state, sxml_output_stream_write(sink, (sxml_byte_view){(const uint8_t *)fcomment,
                                                               sizeof fcomment}) == SXML_STATUS_OK);
    const uint32_t header_crc = sxml_crc32_update(0U, sxml_output_buffer_get_bytes(packet));
    const uint8_t crc16[2] = {(uint8_t)(header_crc & 0xFFU), (uint8_t)((header_crc >> 8U) & 0xFFU)};
    SXML_TEST_EXPECT(state,
                     sxml_output_stream_write(sink, (sxml_byte_view){crc16, 2U}) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_output_stream_write(
                                sink, (sxml_byte_view){raw_deflate.bytes,
                                                       raw_deflate.byte_count}) == SXML_STATUS_OK);
    const uint32_t body_crc = sxml_crc32_update(0U, body_view);
    const uint32_t body_size = (uint32_t)body_view.byte_count;
    const uint8_t trailer[8] = {
        (uint8_t)(body_crc & 0xFFU),         (uint8_t)((body_crc >> 8U) & 0xFFU),
        (uint8_t)((body_crc >> 16U) & 0xFFU), (uint8_t)((body_crc >> 24U) & 0xFFU),
        (uint8_t)(body_size & 0xFFU),         (uint8_t)((body_size >> 8U) & 0xFFU),
        (uint8_t)((body_size >> 16U) & 0xFFU), (uint8_t)((body_size >> 24U) & 0xFFU)};
    SXML_TEST_EXPECT(state, sxml_output_stream_write(sink, (sxml_byte_view){trailer, 8U}) ==
                                SXML_STATUS_OK);
    sxml_allocator_release(allocator, raw_deflate.bytes);

    chunked_reader source = {.view = sxml_output_buffer_get_bytes(packet), .offset = 0, .max_chunk = 1U};
    sxml_gzip_reader *reader = NULL;
    SXML_TEST_EXPECT(
        state, sxml_gzip_reader_create(
                   &(sxml_gzip_reader_configuration){
                       .allocator = allocator,
                       .upstream = {.state = &source, .operations = &chunked_reader_operations}},
                   &reader) == SXML_STATUS_OK);
    sxml_output_buffer *decoded = make_buffer(state, allocator);
    SXML_TEST_EXPECT(state, read_all_from_reader(sxml_gzip_reader_as_byte_reader(reader), 5U,
                                                 decoded) == SXML_STATUS_OK);
    const sxml_byte_view decoded_view = sxml_output_buffer_get_bytes(decoded);
    SXML_TEST_EXPECT(state,
                     decoded_view.byte_count == body_view.byte_count &&
                         memcmp(decoded_view.bytes, body_view.bytes, body_view.byte_count) == 0);
    sxml_gzip_reader_destroy(reader);
    sxml_output_buffer_destroy(decoded);
    sxml_output_buffer_destroy(packet);
}

static const sxml_test_case gzip_stream_test_cases[] = {
    {.name = "incremental_deflate_and_inflate", .function = test_incremental_deflate_and_inflate},
    {.name = "gzip_round_trip_and_concatenated", .function = test_gzip_round_trip_and_concatenated},
    {.name = "gzip_optional_header_flags", .function = test_gzip_optional_header_flags},
};

int main(int argument_count, char **arguments) {
    return sxml_test_run_suite(
        &(sxml_test_suite){
            .name = "gzip_stream",
            .cases = gzip_stream_test_cases,
            .case_count = SXML_TEST_COUNT(gzip_stream_test_cases),
        },
        (sxml_test_command_line){
            .argument_count = argument_count,
            .arguments = arguments,
        });
}
