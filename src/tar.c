/*
 * Streaming POSIX ustar tar reader and writer (src/tar_internal.h,
 * docs/BUNDLES.md).
 */
#include "tar_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum {
    SXML_TAR_NAME_OFFSET = 0U,
    SXML_TAR_NAME_SIZE = 100U,
    SXML_TAR_MODE_OFFSET = 100U,
    SXML_TAR_UID_OFFSET = 108U,
    SXML_TAR_GID_OFFSET = 116U,
    SXML_TAR_SIZE_OFFSET = 124U,
    SXML_TAR_SIZE_FIELD_SIZE = 12U,
    SXML_TAR_MTIME_OFFSET = 136U,
    SXML_TAR_CHKSUM_OFFSET = 148U,
    SXML_TAR_CHKSUM_FIELD_SIZE = 8U,
    SXML_TAR_TYPEFLAG_OFFSET = 156U,
    SXML_TAR_MAGIC_OFFSET = 257U,
    SXML_TAR_VERSION_OFFSET = 263U,
    SXML_TAR_PREFIX_OFFSET = 345U,
    SXML_TAR_PREFIX_SIZE = 155U,
    SXML_TAR_SKIP_SCRATCH_SIZE = 4096U,
};

static bool sxml_tar_path_is_safe(sxml_byte_view path) {
    if (path.byte_count == 0 || path.byte_count > SXML_TAR_MAX_PATH_BYTE_COUNT ||
        path.bytes[0] == '/') {
        return false;
    }
    size_t segment_start = 0;
    for (size_t index = 0; index <= path.byte_count; index += 1) {
        const bool is_sep = index == path.byte_count || path.bytes[index] == '/';
        if (!is_sep) {
            if (path.bytes[index] == '\0' || path.bytes[index] == '\\') {
                return false;
            }
            continue;
        }
        const size_t segment_length = index - segment_start;
        if (segment_length == 2U && path.bytes[segment_start] == '.' &&
            path.bytes[segment_start + 1U] == '.') {
            return false;
        }
        segment_start = index + 1U;
    }
    return true;
}

static uint32_t sxml_tar_header_checksum(const uint8_t block[SXML_TAR_BLOCK_BYTE_COUNT]) {
    uint32_t sum = 0U;
    for (size_t index = 0; index < SXML_TAR_BLOCK_BYTE_COUNT; index += 1) {
        if (index >= SXML_TAR_CHKSUM_OFFSET &&
            index < SXML_TAR_CHKSUM_OFFSET + SXML_TAR_CHKSUM_FIELD_SIZE) {
            sum += (uint32_t)' ';
        } else {
            sum += (uint32_t)block[index];
        }
    }
    return sum;
}

static bool sxml_tar_block_is_zero(const uint8_t block[SXML_TAR_BLOCK_BYTE_COUNT]) {
    for (size_t index = 0; index < SXML_TAR_BLOCK_BYTE_COUNT; index += 1) {
        if (block[index] != 0U) {
            return false;
        }
    }
    return true;
}

static void sxml_tar_write_octal(sxml_memory_view field, uint64_t value) {
    if (field.byte_count < 2U) {
        return;
    }
    memset(field.bytes, '0', field.byte_count - 1U);
    field.bytes[field.byte_count - 1U] = '\0';
    size_t position = field.byte_count - 1U;
    while (position > 0 && value > 0) {
        position -= 1;
        field.bytes[position] = (uint8_t)('0' + (value & 7U));
        value >>= 3U;
    }
}

SXML_NODISCARD static sxml_status sxml_tar_parse_octal(sxml_byte_view field, uint64_t *out_value) {
    size_t index = 0;
    while (index < field.byte_count && (field.bytes[index] == ' ' || field.bytes[index] == '\0')) {
        index += 1;
    }
    uint64_t value = 0;
    bool has_digit = false;
    while (index < field.byte_count && field.bytes[index] != ' ' && field.bytes[index] != '\0') {
        const uint8_t digit = field.bytes[index];
        if (digit < '0' || digit > '7') {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        if (value > (UINT64_MAX >> 3U)) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        value = (value << 3U) | (uint64_t)(digit - '0');
        has_digit = true;
        index += 1;
    }
    if (!has_digit) {
        *out_value = 0;
        return SXML_STATUS_OK;
    }
    *out_value = value;
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------------- Tar writer */

struct sxml_tar_writer {
    sxml_allocator allocator;
    sxml_output_stream downstream;
    bool is_finished;
};

sxml_status sxml_tar_writer_create(const sxml_tar_writer_configuration *configuration,
                                   sxml_tar_writer **out_writer) {
    if (configuration == NULL || out_writer == NULL ||
        configuration->downstream.operations == NULL ||
        configuration->downstream.operations->write == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_writer = NULL;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        configuration->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_tar_writer),
                                  .alignment = alignof(sxml_tar_writer)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_tar_writer *writer = memory;
    *writer = (sxml_tar_writer){.allocator = configuration->allocator,
                                .downstream = configuration->downstream,
                                .is_finished = false};
    *out_writer = writer;
    return SXML_STATUS_OK;
}

void sxml_tar_writer_destroy(sxml_tar_writer *writer) {
    if (writer == NULL) {
        return;
    }
    const sxml_allocator allocator = writer->allocator;
    sxml_allocator_release(allocator, writer);
}

static bool sxml_tar_split_path(sxml_byte_view path, sxml_byte_view *prefix, sxml_byte_view *name) {
    if (path.byte_count <= SXML_TAR_NAME_SIZE) {
        *prefix = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
        *name = path;
        return true;
    }
    for (size_t split = path.byte_count - 1U; split > 0; split -= 1) {
        if (path.bytes[split] == '/' && split <= SXML_TAR_PREFIX_SIZE &&
            path.byte_count - split - 1U <= SXML_TAR_NAME_SIZE &&
            path.byte_count - split - 1U > 0) {
            *prefix = (sxml_byte_view){.bytes = path.bytes, .byte_count = split};
            *name = (sxml_byte_view){.bytes = path.bytes + split + 1U,
                                     .byte_count = path.byte_count - split - 1U};
            return true;
        }
    }
    return false;
}

sxml_status sxml_tar_writer_write_entry(sxml_tar_writer *writer,
                                        const sxml_tar_entry_write *entry) {
    if (writer == NULL || entry == NULL || writer->is_finished ||
        (entry->content.bytes == NULL && entry->content.byte_count > 0) ||
        !sxml_tar_path_is_safe(entry->path)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_byte_view prefix = {0};
    sxml_byte_view name = {0};
    if (!sxml_tar_split_path(entry->path, &prefix, &name)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    /* Standard ustar octal size field holds up to 8 GiB - 1 (11 octal digits). */
    if ((uint64_t)entry->content.byte_count > UINT64_C(077777777777)) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    uint8_t header[SXML_TAR_BLOCK_BYTE_COUNT];
    memset(header, 0, sizeof header);
    memcpy(header + SXML_TAR_NAME_OFFSET, name.bytes, name.byte_count);
    sxml_tar_write_octal((sxml_memory_view){.bytes = header + SXML_TAR_MODE_OFFSET, .byte_count = 8U},
                         0644U);
    sxml_tar_write_octal((sxml_memory_view){.bytes = header + SXML_TAR_UID_OFFSET, .byte_count = 8U},
                         0U);
    sxml_tar_write_octal((sxml_memory_view){.bytes = header + SXML_TAR_GID_OFFSET, .byte_count = 8U},
                         0U);
    sxml_tar_write_octal(
        (sxml_memory_view){.bytes = header + SXML_TAR_SIZE_OFFSET,
                           .byte_count = SXML_TAR_SIZE_FIELD_SIZE},
        (uint64_t)entry->content.byte_count);
    sxml_tar_write_octal(
        (sxml_memory_view){.bytes = header + SXML_TAR_MTIME_OFFSET, .byte_count = 12U}, 0U);
    header[SXML_TAR_TYPEFLAG_OFFSET] = (uint8_t)'0';
    memcpy(header + SXML_TAR_MAGIC_OFFSET, "ustar", 6U);
    header[SXML_TAR_VERSION_OFFSET] = (uint8_t)'0';
    header[SXML_TAR_VERSION_OFFSET + 1U] = (uint8_t)'0';
    if (prefix.byte_count > 0) {
        memcpy(header + SXML_TAR_PREFIX_OFFSET, prefix.bytes, prefix.byte_count);
    }
    const uint32_t checksum = sxml_tar_header_checksum(header);
    sxml_tar_write_octal(
        (sxml_memory_view){.bytes = header + SXML_TAR_CHKSUM_OFFSET, .byte_count = 7U}, checksum);
    header[SXML_TAR_CHKSUM_OFFSET + 7U] = (uint8_t)' ';

    sxml_status status = sxml_output_stream_write(
        writer->downstream, (sxml_byte_view){.bytes = header, .byte_count = sizeof header});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (entry->content.byte_count > 0) {
        status = sxml_output_stream_write(writer->downstream, entry->content);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const size_t remainder = entry->content.byte_count % SXML_TAR_BLOCK_BYTE_COUNT;
        if (remainder != 0) {
            uint8_t padding[SXML_TAR_BLOCK_BYTE_COUNT];
            memset(padding, 0, sizeof padding);
            status = sxml_output_stream_write(
                writer->downstream,
                (sxml_byte_view){.bytes = padding,
                                 .byte_count = SXML_TAR_BLOCK_BYTE_COUNT - remainder});
        }
    }
    return status;
}

sxml_status sxml_tar_writer_finish(sxml_tar_writer *writer) {
    if (writer == NULL || writer->is_finished) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    writer->is_finished = true;
    uint8_t trailer[2U * SXML_TAR_BLOCK_BYTE_COUNT];
    memset(trailer, 0, sizeof trailer);
    return sxml_output_stream_write(
        writer->downstream, (sxml_byte_view){.bytes = trailer, .byte_count = sizeof trailer});
}

/* ----------------------------------------------------------- Tar reader */

struct sxml_tar_reader {
    sxml_allocator allocator;
    sxml_byte_reader upstream;
    bool upstream_ended;
    bool archive_ended;
    size_t stream_offset;
    size_t entry_remaining;
    size_t entry_padding;
    uint8_t path_storage[SXML_TAR_MAX_PATH_BYTE_COUNT + 1U];
    size_t path_byte_count;
};

SXML_NODISCARD static sxml_status sxml_tar_reader_read_exact(sxml_tar_reader *reader,
                                                             sxml_memory_view destination) {
    size_t filled = 0;
    while (filled < destination.byte_count) {
        if (reader->upstream_ended) {
            return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
        }
        sxml_byte_reading reading = {0};
        sxml_status status = reader->upstream.operations->read(
            reader->upstream.state,
            (sxml_memory_view){.bytes = destination.bytes + filled,
                               .byte_count = destination.byte_count - filled},
            &reading);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        filled += reading.byte_count;
        reader->stream_offset += reading.byte_count;
        if (reading.is_end) {
            reader->upstream_ended = true;
        }
        if (reading.byte_count == 0 && !reading.is_end) {
            return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
        }
    }
    return SXML_STATUS_OK;
}

SXML_NODISCARD static sxml_status sxml_tar_reader_discard(sxml_tar_reader *reader,
                                                          size_t byte_count) {
    uint8_t scratch[SXML_TAR_SKIP_SCRATCH_SIZE];
    size_t remaining = byte_count;
    while (remaining > 0) {
        const size_t step = remaining < sizeof scratch ? remaining : sizeof scratch;
        sxml_status status = sxml_tar_reader_read_exact(
            reader, (sxml_memory_view){.bytes = scratch, .byte_count = step});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        remaining -= step;
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_tar_reader_create(const sxml_tar_reader_configuration *configuration,
                                   sxml_tar_reader **out_reader) {
    if (configuration == NULL || out_reader == NULL ||
        configuration->upstream.operations == NULL ||
        configuration->upstream.operations->read == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_reader = NULL;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        configuration->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_tar_reader),
                                  .alignment = alignof(sxml_tar_reader)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_tar_reader *reader = memory;
    memset(reader, 0, sizeof *reader);
    reader->allocator = configuration->allocator;
    reader->upstream = configuration->upstream;
    *out_reader = reader;
    return SXML_STATUS_OK;
}

void sxml_tar_reader_destroy(sxml_tar_reader *reader) {
    if (reader == NULL) {
        return;
    }
    const sxml_allocator allocator = reader->allocator;
    sxml_allocator_release(allocator, reader);
}

sxml_status sxml_tar_reader_skip_entry(sxml_tar_reader *reader) {
    if (reader == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const size_t to_skip = reader->entry_remaining + reader->entry_padding;
    reader->entry_remaining = 0;
    reader->entry_padding = 0;
    if (to_skip == 0) {
        return SXML_STATUS_OK;
    }
    return sxml_tar_reader_discard(reader, to_skip);
}

static size_t sxml_tar_c_string_length(sxml_byte_view field) {
    for (size_t index = 0; index < field.byte_count; index += 1) {
        if (field.bytes[index] == '\0') {
            return index;
        }
    }
    return field.byte_count;
}

sxml_status sxml_tar_reader_next(sxml_tar_reader *reader, sxml_tar_next_result *result) {
    if (reader == NULL || result == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    memset(result, 0, sizeof *result);
    if (reader->archive_ended) {
        return SXML_STATUS_OK;
    }
    sxml_status status = sxml_tar_reader_skip_entry(reader);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint8_t header[SXML_TAR_BLOCK_BYTE_COUNT];
    size_t header_filled = 0;
    while (header_filled < sizeof header) {
        if (reader->upstream_ended) {
            if (header_filled == 0) {
                reader->archive_ended = true;
                return SXML_STATUS_OK;
            }
            return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
        }
        sxml_byte_reading reading = {0};
        status = reader->upstream.operations->read(
            reader->upstream.state,
            (sxml_memory_view){.bytes = header + header_filled,
                               .byte_count = sizeof header - header_filled},
            &reading);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        header_filled += reading.byte_count;
        reader->stream_offset += reading.byte_count;
        if (reading.is_end) {
            reader->upstream_ended = true;
        }
        if (reading.byte_count == 0 && !reading.is_end) {
            return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
        }
    }
    if (sxml_tar_block_is_zero(header)) {
        reader->archive_ended = true;
        return SXML_STATUS_OK;
    }
    uint64_t stored_checksum = 0;
    status = sxml_tar_parse_octal(
        (sxml_byte_view){.bytes = header + SXML_TAR_CHKSUM_OFFSET,
                         .byte_count = SXML_TAR_CHKSUM_FIELD_SIZE},
        &stored_checksum);
    if (status != SXML_STATUS_OK || stored_checksum != (uint64_t)sxml_tar_header_checksum(header)) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    uint64_t entry_size = 0;
    status = sxml_tar_parse_octal(
        (sxml_byte_view){.bytes = header + SXML_TAR_SIZE_OFFSET,
                         .byte_count = SXML_TAR_SIZE_FIELD_SIZE},
        &entry_size);
    if (status != SXML_STATUS_OK || entry_size > SIZE_MAX) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    const size_t name_length = sxml_tar_c_string_length(
        (sxml_byte_view){.bytes = header + SXML_TAR_NAME_OFFSET, .byte_count = SXML_TAR_NAME_SIZE});
    const bool is_ustar = memcmp(header + SXML_TAR_MAGIC_OFFSET, "ustar", 5U) == 0;
    const size_t prefix_length =
        is_ustar ? sxml_tar_c_string_length((sxml_byte_view){
                       .bytes = header + SXML_TAR_PREFIX_OFFSET, .byte_count = SXML_TAR_PREFIX_SIZE})
                 : 0U;
    const size_t total_path_length =
        prefix_length > 0 ? prefix_length + 1U + name_length : name_length;
    if (total_path_length == 0 || total_path_length > SXML_TAR_MAX_PATH_BYTE_COUNT) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    size_t write_offset = 0;
    if (prefix_length > 0) {
        memcpy(reader->path_storage, header + SXML_TAR_PREFIX_OFFSET, prefix_length);
        reader->path_storage[prefix_length] = '/';
        write_offset = prefix_length + 1U;
    }
    memcpy(reader->path_storage + write_offset, header + SXML_TAR_NAME_OFFSET, name_length);
    reader->path_storage[total_path_length] = '\0';
    reader->path_byte_count = total_path_length;
    const sxml_byte_view path_view = {.bytes = reader->path_storage,
                                      .byte_count = reader->path_byte_count};
    if (!sxml_tar_path_is_safe(path_view)) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    reader->entry_remaining = (size_t)entry_size;
    const size_t remainder = reader->entry_remaining % SXML_TAR_BLOCK_BYTE_COUNT;
    reader->entry_padding = remainder == 0 ? 0U : SXML_TAR_BLOCK_BYTE_COUNT - remainder;
    result->has_entry = 1U;
    result->header = (sxml_tar_entry_header){.path = path_view,
                                             .byte_count = reader->entry_remaining,
                                             .data_offset = reader->stream_offset,
                                             .type_flag = header[SXML_TAR_TYPEFLAG_OFFSET]};
    return SXML_STATUS_OK;
}

static sxml_status sxml_tar_entry_read(void *state, sxml_memory_view buffer,
                                       sxml_byte_reading *reading) {
    sxml_tar_reader *reader = state;
    if (reader->entry_remaining == 0) {
        reading->byte_count = 0;
        reading->is_end = true;
        return SXML_STATUS_OK;
    }
    const size_t want =
        reader->entry_remaining < buffer.byte_count ? reader->entry_remaining : buffer.byte_count;
    if (reader->upstream_ended) {
        return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
    }
    sxml_byte_reading raw = {0};
    sxml_status status = reader->upstream.operations->read(
        reader->upstream.state, (sxml_memory_view){.bytes = buffer.bytes, .byte_count = want},
        &raw);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    reader->stream_offset += raw.byte_count;
    reader->entry_remaining -= raw.byte_count;
    if (raw.is_end) {
        reader->upstream_ended = true;
        if (reader->entry_remaining > 0) {
            return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
        }
    }
    reading->byte_count = raw.byte_count;
    reading->is_end = reader->entry_remaining == 0;
    return SXML_STATUS_OK;
}

static const sxml_byte_reader_operations sxml_tar_entry_reader_operations = {
    .read = sxml_tar_entry_read,
};

sxml_byte_reader sxml_tar_reader_entry_reader(sxml_tar_reader *reader) {
    return (sxml_byte_reader){.state = reader, .operations = &sxml_tar_entry_reader_operations};
}
