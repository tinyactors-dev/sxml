/*
 * Streaming RFC 1952 gzip reader/writer and byte-reader adapters over
 * incremental DEFLATE (src/deflate_internal.h, docs/BUNDLES.md).
 */
#include "gzip_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "deflate_internal.h"

enum {
    SXML_GZIP_ID1 = 0x1FU,
    SXML_GZIP_ID2 = 0x8BU,
    SXML_GZIP_METHOD_DEFLATE = 8U,
    SXML_GZIP_FLAG_FHCRC = 1U << 1U,
    SXML_GZIP_FLAG_FEXTRA = 1U << 2U,
    SXML_GZIP_FLAG_FNAME = 1U << 3U,
    SXML_GZIP_FLAG_FCOMMENT = 1U << 4U,
    SXML_GZIP_FLAG_RESERVED_MASK = 0xE0U,
    SXML_GZIP_OS_UNKNOWN = 255U,
    SXML_GZIP_HEADER_BYTE_COUNT = 10U,
    SXML_GZIP_TRAILER_BYTE_COUNT = 8U,
    SXML_GZIP_INPUT_CHUNK_BYTE_COUNT = 4096U,
};

static const uint32_t sxml_gzip_crc32_polynomial = UINT32_C(0xEDB88320);

uint32_t sxml_crc32_update(uint32_t current, sxml_byte_view bytes) {
    uint32_t accumulator = ~current;
    for (size_t byte_index = 0; byte_index < bytes.byte_count; byte_index += 1) {
        accumulator ^= (uint32_t)bytes.bytes[byte_index];
        for (uint32_t bit_index = 0; bit_index < 8U; bit_index += 1) {
            const uint32_t mask = (uint32_t)(-(int32_t)(accumulator & 1U));
            accumulator = (accumulator >> 1U) ^ (sxml_gzip_crc32_polynomial & mask);
        }
    }
    return ~accumulator;
}

static uint32_t read_little_endian_uint32(const uint8_t bytes[4]) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) |
           ((uint32_t)bytes[3] << 24U);
}

static void write_little_endian_uint32(uint8_t bytes[4], uint32_t value) {
    bytes[0] = (uint8_t)(value & 0xFFU);
    bytes[1] = (uint8_t)((value >> 8U) & 0xFFU);
    bytes[2] = (uint8_t)((value >> 16U) & 0xFFU);
    bytes[3] = (uint8_t)((value >> 24U) & 0xFFU);
}

/* ----------------------------------------------------- Byte-view reader */

static sxml_status sxml_byte_view_reader_read(void *state, sxml_memory_view buffer,
                                              sxml_byte_reading *reading) {
    sxml_byte_view_reader *reader = state;
    if (reader->offset >= reader->view.byte_count) {
        reading->byte_count = 0;
        reading->is_end = true;
        return SXML_STATUS_OK;
    }
    const size_t remaining = reader->view.byte_count - reader->offset;
    const size_t count = remaining < buffer.byte_count ? remaining : buffer.byte_count;
    if (count > 0) {
        memcpy(buffer.bytes, reader->view.bytes + reader->offset, count);
        reader->offset += count;
    }
    reading->byte_count = count;
    reading->is_end = reader->offset >= reader->view.byte_count;
    return SXML_STATUS_OK;
}

static const sxml_byte_reader_operations sxml_byte_view_reader_operations = {
    .read = sxml_byte_view_reader_read,
};

sxml_byte_reader sxml_byte_view_reader_as_byte_reader(sxml_byte_view_reader *reader) {
    return (sxml_byte_reader){.state = reader, .operations = &sxml_byte_view_reader_operations};
}

/* ------------------------------------------------------- Gzip push writer */

struct sxml_gzip_writer {
    sxml_allocator allocator;
    sxml_output_stream downstream;
    sxml_deflater *deflater;
    uint32_t crc32;
    uint32_t input_size;
    bool is_finished;
};

sxml_status sxml_gzip_writer_create(const sxml_gzip_writer_configuration *configuration,
                                    sxml_gzip_writer **out_writer) {
    if (configuration == NULL || out_writer == NULL ||
        configuration->downstream.operations == NULL ||
        configuration->downstream.operations->write == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_writer = NULL;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        configuration->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_gzip_writer),
                                  .alignment = alignof(sxml_gzip_writer)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_gzip_writer *writer = memory;
    *writer = (sxml_gzip_writer){.allocator = configuration->allocator,
                                 .downstream = configuration->downstream,
                                 .deflater = NULL,
                                 .crc32 = 0U,
                                 .input_size = 0U,
                                 .is_finished = false};
    const uint8_t header[SXML_GZIP_HEADER_BYTE_COUNT] = {
        SXML_GZIP_ID1, SXML_GZIP_ID2, SXML_GZIP_METHOD_DEFLATE, 0U, 0U, 0U, 0U, 0U, 0U,
        SXML_GZIP_OS_UNKNOWN};
    status = sxml_output_stream_write(
        writer->downstream, (sxml_byte_view){.bytes = header, .byte_count = sizeof header});
    if (status == SXML_STATUS_OK) {
        status = sxml_deflater_create(
            &(sxml_deflater_configuration){.allocator = configuration->allocator,
                                           .downstream = configuration->downstream},
            &writer->deflater);
    }
    if (status != SXML_STATUS_OK) {
        sxml_gzip_writer_destroy(writer);
        return status;
    }
    *out_writer = writer;
    return SXML_STATUS_OK;
}

void sxml_gzip_writer_destroy(sxml_gzip_writer *writer) {
    if (writer == NULL) {
        return;
    }
    const sxml_allocator allocator = writer->allocator;
    sxml_deflater_destroy(writer->deflater);
    sxml_allocator_release(allocator, writer);
}

sxml_status sxml_gzip_writer_write(sxml_gzip_writer *writer, sxml_byte_view bytes) {
    if (writer == NULL || (bytes.bytes == NULL && bytes.byte_count > 0) || writer->is_finished) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (bytes.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    writer->crc32 = sxml_crc32_update(writer->crc32, bytes);
    writer->input_size += (uint32_t)bytes.byte_count;
    return sxml_deflater_write(writer->deflater, bytes);
}

sxml_status sxml_gzip_writer_finish(sxml_gzip_writer *writer) {
    if (writer == NULL || writer->is_finished) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    writer->is_finished = true;
    sxml_status status = sxml_deflater_finish(writer->deflater);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint8_t trailer[SXML_GZIP_TRAILER_BYTE_COUNT];
    write_little_endian_uint32(trailer, writer->crc32);
    write_little_endian_uint32(trailer + 4U, writer->input_size);
    return sxml_output_stream_write(
        writer->downstream, (sxml_byte_view){.bytes = trailer, .byte_count = sizeof trailer});
}

static sxml_status sxml_gzip_writer_stream_write(void *state, sxml_byte_view bytes) {
    return sxml_gzip_writer_write(state, bytes);
}

static const sxml_output_stream_operations sxml_gzip_writer_stream_operations = {
    .write = sxml_gzip_writer_stream_write,
};

sxml_output_stream sxml_gzip_writer_as_output_stream(sxml_gzip_writer *writer) {
    return (sxml_output_stream){.state = writer, .operations = &sxml_gzip_writer_stream_operations};
}

/* ------------------------------------------------------- Gzip pull reader */

typedef enum sxml_gzip_reader_phase {
    SXML_GZIP_READER_PHASE_HEADER = 0,
    SXML_GZIP_READER_PHASE_BODY,
    SXML_GZIP_READER_PHASE_TRAILER,
    SXML_GZIP_READER_PHASE_NEXT_MEMBER,
    SXML_GZIP_READER_PHASE_DONE,
} sxml_gzip_reader_phase;

struct sxml_gzip_reader {
    sxml_allocator allocator;
    sxml_byte_reader upstream;
    size_t maximum_output_byte_count;
    size_t total_output_byte_count;
    sxml_inflater *inflater;
    sxml_gzip_reader_phase phase;
    uint32_t member_crc32;
    uint32_t member_output_size;
    bool upstream_ended;
    size_t input_offset;
    size_t input_fill;
    uint8_t input_storage[SXML_GZIP_INPUT_CHUNK_BYTE_COUNT + 16U];
};

SXML_NODISCARD static sxml_status sxml_gzip_reader_refill(sxml_gzip_reader *reader) {
    if (reader->input_offset > 0) {
        const size_t remaining = reader->input_fill - reader->input_offset;
        if (remaining > 0) {
            memmove(reader->input_storage, reader->input_storage + reader->input_offset, remaining);
        }
        reader->input_offset = 0;
        reader->input_fill = remaining;
    }
    if (reader->upstream_ended || reader->input_fill >= sizeof reader->input_storage) {
        return SXML_STATUS_OK;
    }
    sxml_byte_reading reading = {0};
    sxml_status status = reader->upstream.operations->read(
        reader->upstream.state,
        (sxml_memory_view){.bytes = reader->input_storage + reader->input_fill,
                           .byte_count = sizeof reader->input_storage - reader->input_fill},
        &reading);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    reader->input_fill += reading.byte_count;
    if (reading.is_end) {
        reader->upstream_ended = true;
    }
    return SXML_STATUS_OK;
}

SXML_NODISCARD static sxml_status sxml_gzip_reader_read_exact(sxml_gzip_reader *reader,
                                                              sxml_memory_view destination) {
    size_t filled = 0;
    while (filled < destination.byte_count) {
        if (reader->input_offset >= reader->input_fill) {
            if (reader->upstream_ended) {
                return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
            }
            sxml_status status = sxml_gzip_reader_refill(reader);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            continue;
        }
        const size_t available = reader->input_fill - reader->input_offset;
        const size_t remaining = destination.byte_count - filled;
        const size_t step = available < remaining ? available : remaining;
        memcpy(destination.bytes + filled, reader->input_storage + reader->input_offset, step);
        reader->input_offset += step;
        filled += step;
    }
    return SXML_STATUS_OK;
}

SXML_NODISCARD static sxml_status sxml_gzip_reader_skip_zero_terminated(sxml_gzip_reader *reader,
                                                                        uint32_t *header_crc) {
    for (;;) {
        uint8_t byte = 0;
        sxml_status status = sxml_gzip_reader_read_exact(
            reader, (sxml_memory_view){.bytes = &byte, .byte_count = 1U});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        *header_crc =
            sxml_crc32_update(*header_crc, (sxml_byte_view){.bytes = &byte, .byte_count = 1U});
        if (byte == 0U) {
            return SXML_STATUS_OK;
        }
    }
}

SXML_NODISCARD static sxml_status sxml_gzip_reader_parse_header(sxml_gzip_reader *reader) {
    uint8_t header[SXML_GZIP_HEADER_BYTE_COUNT];
    sxml_status status = sxml_gzip_reader_read_exact(
        reader, (sxml_memory_view){.bytes = header, .byte_count = sizeof header});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (header[0] != SXML_GZIP_ID1 || header[1] != SXML_GZIP_ID2 ||
        header[2] != SXML_GZIP_METHOD_DEFLATE ||
        (header[3] & SXML_GZIP_FLAG_RESERVED_MASK) != 0U) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    uint32_t header_crc = sxml_crc32_update(
        0U, (sxml_byte_view){.bytes = header, .byte_count = sizeof header});
    const uint8_t flags = header[3];
    if ((flags & SXML_GZIP_FLAG_FEXTRA) != 0U) {
        uint8_t extra_length_bytes[2];
        status = sxml_gzip_reader_read_exact(
            reader, (sxml_memory_view){.bytes = extra_length_bytes, .byte_count = 2U});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        header_crc = sxml_crc32_update(
            header_crc, (sxml_byte_view){.bytes = extra_length_bytes, .byte_count = 2U});
        const uint16_t extra_length =
            (uint16_t)((uint16_t)extra_length_bytes[0] | ((uint16_t)extra_length_bytes[1] << 8U));
        for (uint16_t extra_index = 0; extra_index < extra_length; extra_index += 1) {
            uint8_t extra_byte = 0;
            status = sxml_gzip_reader_read_exact(
                reader, (sxml_memory_view){.bytes = &extra_byte, .byte_count = 1U});
            if (status != SXML_STATUS_OK) {
                return status;
            }
            header_crc = sxml_crc32_update(
                header_crc, (sxml_byte_view){.bytes = &extra_byte, .byte_count = 1U});
        }
    }
    if ((flags & SXML_GZIP_FLAG_FNAME) != 0U) {
        status = sxml_gzip_reader_skip_zero_terminated(reader, &header_crc);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if ((flags & SXML_GZIP_FLAG_FCOMMENT) != 0U) {
        status = sxml_gzip_reader_skip_zero_terminated(reader, &header_crc);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if ((flags & SXML_GZIP_FLAG_FHCRC) != 0U) {
        uint8_t crc_bytes[2];
        status = sxml_gzip_reader_read_exact(
            reader, (sxml_memory_view){.bytes = crc_bytes, .byte_count = 2U});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const uint16_t expected_crc16 =
            (uint16_t)((uint16_t)crc_bytes[0] | ((uint16_t)crc_bytes[1] << 8U));
        if (expected_crc16 != (uint16_t)(header_crc & 0xFFFFU)) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
    }
    sxml_inflater_destroy(reader->inflater);
    reader->inflater = NULL;
    status = sxml_inflater_create(
        &(sxml_inflater_configuration){.allocator = reader->allocator,
                                       .maximum_output_byte_count = 0U},
        &reader->inflater);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    reader->member_crc32 = 0U;
    reader->member_output_size = 0U;
    reader->phase = SXML_GZIP_READER_PHASE_BODY;
    return SXML_STATUS_OK;
}

static void sxml_gzip_reader_prepend_unused(sxml_gzip_reader *reader, sxml_byte_view unused) {
    if (unused.byte_count == 0) {
        return;
    }
    const size_t remaining = reader->input_fill - reader->input_offset;
    memmove(reader->input_storage + unused.byte_count, reader->input_storage + reader->input_offset,
            remaining);
    memcpy(reader->input_storage, unused.bytes, unused.byte_count);
    reader->input_offset = 0;
    reader->input_fill = unused.byte_count + remaining;
}

SXML_NODISCARD static sxml_status sxml_gzip_reader_verify_trailer(sxml_gzip_reader *reader) {
    uint8_t trailer[SXML_GZIP_TRAILER_BYTE_COUNT];
    sxml_status status = sxml_gzip_reader_read_exact(
        reader, (sxml_memory_view){.bytes = trailer, .byte_count = sizeof trailer});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint32_t expected_crc = read_little_endian_uint32(trailer);
    const uint32_t expected_size = read_little_endian_uint32(trailer + 4U);
    if (expected_crc != reader->member_crc32 || expected_size != reader->member_output_size) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    reader->phase = SXML_GZIP_READER_PHASE_NEXT_MEMBER;
    return SXML_STATUS_OK;
}

static sxml_status sxml_gzip_reader_read(void *state, sxml_memory_view buffer,
                                         sxml_byte_reading *reading) {
    sxml_gzip_reader *reader = state;
    size_t produced_total = 0;
    while (reader->phase != SXML_GZIP_READER_PHASE_DONE) {
        switch (reader->phase) {
        case SXML_GZIP_READER_PHASE_HEADER: {
            sxml_status status = sxml_gzip_reader_parse_header(reader);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            break;
        }
        case SXML_GZIP_READER_PHASE_BODY: {
            if (produced_total >= buffer.byte_count) {
                reading->byte_count = produced_total;
                reading->is_end = false;
                return SXML_STATUS_OK;
            }
            if (reader->input_offset >= reader->input_fill && !reader->upstream_ended) {
                sxml_status status = sxml_gzip_reader_refill(reader);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
            }
            const sxml_byte_view input = {
                .bytes = reader->input_storage + reader->input_offset,
                .byte_count = reader->input_fill - reader->input_offset};
            const sxml_memory_view output = {
                .bytes = buffer.bytes + produced_total,
                .byte_count = buffer.byte_count - produced_total};
            sxml_inflate_step_result step_result = {0};
            sxml_status status = sxml_inflater_step(
                reader->inflater,
                &(sxml_inflate_step_request){
                    .input = input,
                    .output = output,
                    .is_end_of_input = reader->upstream_ended ? 1U : 0U},
                &step_result);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            reader->input_offset += step_result.consumed_byte_count;
            if (step_result.produced_byte_count > 0) {
                if (step_result.produced_byte_count >
                    reader->maximum_output_byte_count - reader->total_output_byte_count) {
                    return SXML_STATUS_LIMIT_EXCEEDED;
                }
                const sxml_byte_view produced_view = {
                    .bytes = output.bytes, .byte_count = step_result.produced_byte_count};
                reader->member_crc32 = sxml_crc32_update(reader->member_crc32, produced_view);
                reader->member_output_size += (uint32_t)step_result.produced_byte_count;
                reader->total_output_byte_count += step_result.produced_byte_count;
                produced_total += step_result.produced_byte_count;
            }
            if (step_result.is_finished != 0U) {
                sxml_gzip_reader_prepend_unused(reader,
                                                sxml_inflater_unused_input(reader->inflater));
                reader->phase = SXML_GZIP_READER_PHASE_TRAILER;
            } else if (produced_total > 0) {
                reading->byte_count = produced_total;
                reading->is_end = false;
                return SXML_STATUS_OK;
            }
            break;
        }
        case SXML_GZIP_READER_PHASE_TRAILER: {
            sxml_status status = sxml_gzip_reader_verify_trailer(reader);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            break;
        }
        case SXML_GZIP_READER_PHASE_NEXT_MEMBER: {
            while (reader->input_offset >= reader->input_fill && !reader->upstream_ended) {
                sxml_status status = sxml_gzip_reader_refill(reader);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
            }
            if (reader->input_offset >= reader->input_fill) {
                reader->phase = SXML_GZIP_READER_PHASE_DONE;
            } else {
                /* RFC 1952 section 2.2: concatenated gzip members. */
                reader->phase = SXML_GZIP_READER_PHASE_HEADER;
            }
            break;
        }
        case SXML_GZIP_READER_PHASE_DONE:
            break;
        }
    }
    reading->byte_count = produced_total;
    reading->is_end = true;
    return SXML_STATUS_OK;
}

static const sxml_byte_reader_operations sxml_gzip_reader_operations = {
    .read = sxml_gzip_reader_read,
};

sxml_status sxml_gzip_reader_create(const sxml_gzip_reader_configuration *configuration,
                                    sxml_gzip_reader **out_reader) {
    if (configuration == NULL || out_reader == NULL ||
        configuration->upstream.operations == NULL ||
        configuration->upstream.operations->read == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_reader = NULL;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        configuration->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_gzip_reader),
                                  .alignment = alignof(sxml_gzip_reader)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_gzip_reader *reader = memory;
    memset(reader, 0, sizeof *reader);
    reader->allocator = configuration->allocator;
    reader->upstream = configuration->upstream;
    reader->maximum_output_byte_count = configuration->maximum_output_byte_count == 0
                                            ? SIZE_MAX
                                            : configuration->maximum_output_byte_count;
    reader->phase = SXML_GZIP_READER_PHASE_HEADER;
    *out_reader = reader;
    return SXML_STATUS_OK;
}

void sxml_gzip_reader_destroy(sxml_gzip_reader *reader) {
    if (reader == NULL) {
        return;
    }
    const sxml_allocator allocator = reader->allocator;
    sxml_inflater_destroy(reader->inflater);
    sxml_allocator_release(allocator, reader);
}

sxml_byte_reader sxml_gzip_reader_as_byte_reader(sxml_gzip_reader *reader) {
    return (sxml_byte_reader){.state = reader, .operations = &sxml_gzip_reader_operations};
}

/* -------------------------------------------------- Auto-detect gzip reader */

struct sxml_auto_gzip_reader {
    sxml_allocator allocator;
    sxml_byte_reader upstream;
    size_t maximum_output_byte_count;
    uint8_t prefix_bytes[2];
    size_t prefix_count;
    size_t prefix_offset;
    bool upstream_ended;
    bool detected_gzip;
    sxml_gzip_reader *gzip_reader;
};

static sxml_status sxml_auto_gzip_replay_read(void *state, sxml_memory_view buffer,
                                              sxml_byte_reading *reading) {
    sxml_auto_gzip_reader *reader = state;
    if (reader->prefix_offset < reader->prefix_count) {
        const size_t remaining = reader->prefix_count - reader->prefix_offset;
        const size_t count = remaining < buffer.byte_count ? remaining : buffer.byte_count;
        if (count > 0) {
            memcpy(buffer.bytes, reader->prefix_bytes + reader->prefix_offset, count);
            reader->prefix_offset += count;
        }
        reading->byte_count = count;
        reading->is_end = reader->prefix_offset >= reader->prefix_count && reader->upstream_ended;
        return SXML_STATUS_OK;
    }
    if (reader->upstream_ended) {
        reading->byte_count = 0;
        reading->is_end = true;
        return SXML_STATUS_OK;
    }
    sxml_status status = reader->upstream.operations->read(reader->upstream.state, buffer, reading);
    if (status == SXML_STATUS_OK && reading->is_end) {
        reader->upstream_ended = true;
    }
    return status;
}

static const sxml_byte_reader_operations sxml_auto_gzip_replay_operations = {
    .read = sxml_auto_gzip_replay_read,
};

static sxml_status sxml_auto_gzip_reader_read(void *state, sxml_memory_view buffer,
                                              sxml_byte_reading *reading) {
    sxml_auto_gzip_reader *reader = state;
    if (reader->gzip_reader != NULL) {
        const sxml_byte_reader gzip_stream = sxml_gzip_reader_as_byte_reader(reader->gzip_reader);
        return gzip_stream.operations->read(gzip_stream.state, buffer, reading);
    }
    return sxml_auto_gzip_replay_read(reader, buffer, reading);
}

static const sxml_byte_reader_operations sxml_auto_gzip_reader_operations = {
    .read = sxml_auto_gzip_reader_read,
};

sxml_status sxml_auto_gzip_reader_create(const sxml_auto_gzip_reader_configuration *configuration,
                                         sxml_auto_gzip_reader **out_reader) {
    if (configuration == NULL || out_reader == NULL ||
        configuration->upstream.operations == NULL ||
        configuration->upstream.operations->read == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_reader = NULL;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        configuration->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_auto_gzip_reader),
                                  .alignment = alignof(sxml_auto_gzip_reader)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_auto_gzip_reader *reader = memory;
    memset(reader, 0, sizeof *reader);
    reader->allocator = configuration->allocator;
    reader->upstream = configuration->upstream;
    reader->maximum_output_byte_count = configuration->maximum_output_byte_count;
    while (reader->prefix_count < 2U && !reader->upstream_ended) {
        sxml_byte_reading reading = {0};
        status = reader->upstream.operations->read(
            reader->upstream.state,
            (sxml_memory_view){.bytes = reader->prefix_bytes + reader->prefix_count,
                               .byte_count = 2U - reader->prefix_count},
            &reading);
        if (status != SXML_STATUS_OK) {
            sxml_auto_gzip_reader_destroy(reader);
            return status;
        }
        reader->prefix_count += reading.byte_count;
        if (reading.is_end) {
            reader->upstream_ended = true;
        }
    }
    if (reader->prefix_count == 2U && reader->prefix_bytes[0] == SXML_GZIP_ID1 &&
        reader->prefix_bytes[1] == SXML_GZIP_ID2) {
        reader->detected_gzip = true;
        const sxml_byte_reader replay = {.state = reader,
                                         .operations = &sxml_auto_gzip_replay_operations};
        status = sxml_gzip_reader_create(
            &(sxml_gzip_reader_configuration){
                .allocator = configuration->allocator,
                .upstream = replay,
                .maximum_output_byte_count = configuration->maximum_output_byte_count},
            &reader->gzip_reader);
        if (status != SXML_STATUS_OK) {
            sxml_auto_gzip_reader_destroy(reader);
            return status;
        }
    }
    *out_reader = reader;
    return SXML_STATUS_OK;
}

void sxml_auto_gzip_reader_destroy(sxml_auto_gzip_reader *reader) {
    if (reader == NULL) {
        return;
    }
    const sxml_allocator allocator = reader->allocator;
    sxml_gzip_reader_destroy(reader->gzip_reader);
    sxml_allocator_release(allocator, reader);
}

sxml_byte_reader sxml_auto_gzip_reader_as_byte_reader(sxml_auto_gzip_reader *reader) {
    return (sxml_byte_reader){.state = reader, .operations = &sxml_auto_gzip_reader_operations};
}

bool sxml_auto_gzip_reader_is_gzip(const sxml_auto_gzip_reader *reader) {
    return reader != NULL && reader->detected_gzip;
}
