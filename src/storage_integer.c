#include "sxml/storage.h"

#include "xdm_internal.h"

#include <stdalign.h>

enum { SXML_STORAGE_INTEGER_BYTES = 8 };

struct sxml_storage_integer_import {
    sxml_allocator allocator;
    sxml_storage_reader *reader;
    sxml_storage_range remaining;
    size_t window_bytes;
    size_t position;
    sxml_sequence sequence;
    int64_t *values;
    int64_t single;
    bool reading;
    bool finished;
};

static int64_t decode_integer(const uint8_t bytes[static SXML_STORAGE_INTEGER_BYTES]) {
    uint64_t bits = 0;
    for (unsigned byte_offset = 0; byte_offset < SXML_STORAGE_INTEGER_BYTES; ++byte_offset) {
        bits |= (uint64_t)bytes[byte_offset] << (8U * byte_offset);
    }
    return bits <= INT64_MAX ? (int64_t)bits : -1 - (int64_t)~bits;
}

sxml_status sxml_storage_integer_import_create(
    sxml_allocator allocator, const sxml_storage_integer_import_configuration *configuration,
    sxml_storage_integer_import **import) {
    if (configuration == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_item_heap *heap = configuration->heap;
    const sxml_storage_source source = configuration->source;
    const sxml_storage_range range = configuration->range;
    const size_t window_bytes = configuration->window_bytes;
    if (heap == NULL || import == NULL || range.byte_count % SXML_STORAGE_INTEGER_BYTES != 0 ||
        window_bytes < SXML_STORAGE_INTEGER_BYTES) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (range.offset > source.byte_count || range.byte_count > source.byte_count - range.offset) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_storage_integer_import),
            .alignment = alignof(sxml_storage_integer_import)}, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_storage_integer_import *created = memory;
    *created = (sxml_storage_integer_import){.allocator = allocator, .remaining = range,
        .window_bytes = window_bytes - window_bytes % SXML_STORAGE_INTEGER_BYTES, .sequence = sxml_sequence_empty()};
    status = sxml_storage_reader_create(allocator,
        &(sxml_storage_reader_configuration){.source = source, .maximum_bytes = created->window_bytes},
        &created->reader);
    if (status == SXML_STATUS_OK && range.byte_count / SXML_STORAGE_INTEGER_BYTES >= 2) {
        sxml_packed_integer_output allocated;
        status = sxml_sequence_allocate_packed_integers(heap, range.byte_count / SXML_STORAGE_INTEGER_BYTES,
                                                        &allocated);
        if (status == SXML_STATUS_OK) {
            created->sequence = allocated.sequence;
            created->values = allocated.values;
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_storage_integer_import_destroy(created);
        return status;
    }
    *import = created;
    return SXML_STATUS_OK;
}

void sxml_storage_integer_import_destroy(sxml_storage_integer_import *import) {
    if (import == NULL) {
        return;
    }
    sxml_storage_reader_destroy(import->reader);
    sxml_sequence_release(import->sequence);
    sxml_allocator_release(import->allocator, import);
}

/* Leaves import->reading true while the window's read is pending. */
static sxml_status poll_window(sxml_storage_integer_import *import) {
    if (!import->reading) {
        sxml_storage_range window = import->remaining;
        if (window.byte_count > import->window_bytes) {
            window.byte_count = import->window_bytes;
        }
        const sxml_status status = sxml_storage_reader_begin(import->reader, window);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        import->reading = true;
    }
    sxml_storage_read_result read;
    const sxml_status status = sxml_storage_reader_poll(import->reader, &read);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!read.is_ready) {
        return SXML_STATUS_OK;
    }
    if (import->values == NULL) {
        /* A range of one value has no packed output: its window is that value. */
        if (import->position != 0 || read.bytes.byte_count != SXML_STORAGE_INTEGER_BYTES) {
            return SXML_STATUS_INPUT_OUTPUT_FAILED;
        }
        import->single = decode_integer(read.bytes.bytes);
        import->position = 1;
    } else {
        for (size_t byte_offset = 0; byte_offset < read.bytes.byte_count;
             byte_offset += SXML_STORAGE_INTEGER_BYTES) {
            import->values[import->position++] = decode_integer(read.bytes.bytes + byte_offset);
        }
    }
    import->remaining.offset += read.bytes.byte_count;
    import->remaining.byte_count -= read.bytes.byte_count;
    import->reading = false;
    sxml_storage_reader_clear(import->reader);
    return SXML_STATUS_OK;
}

sxml_status sxml_storage_integer_import_poll(sxml_storage_integer_import *import,
                                             sxml_storage_integer_result *result) {
    if (import == NULL || import->finished || result == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    while (import->remaining.byte_count != 0) {
        const sxml_status status = poll_window(import);
        if (status != SXML_STATUS_OK) {
            import->finished = true;
            return status;
        }
        if (import->reading) {
            *result = (sxml_storage_integer_result){0};
            return SXML_STATUS_OK;
        }
    }
    import->finished = true;
    if (import->position == 1) {
        import->sequence = sxml_sequence_from_item(sxml_atomic_item_from_integer(import->single));
    }
    *result = (sxml_storage_integer_result){.is_ready = true, .sequence = import->sequence};
    import->sequence = sxml_sequence_empty();
    return SXML_STATUS_OK;
}

sxml_status sxml_storage_write_integers(sxml_sequence sequence, sxml_output_stream stream,
                                        sxml_error_record *error_record) {
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(sequence);
    uint8_t bytes[4096];
    size_t used = 0;
    for (;;) {
        sxml_iteration_step item;
        const sxml_status status = sxml_sequence_iterator_next(&iterator, error_record, &item);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!item.has_item) {
            return sxml_output_stream_write(stream, (sxml_byte_view){.bytes = bytes, .byte_count = used});
        }
        if (item.item.representation != SXML_ITEM_REPRESENTATION_INTEGER) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        const uint64_t bits = (uint64_t)item.item.payload.integer;
        for (unsigned byte_offset = 0; byte_offset < SXML_STORAGE_INTEGER_BYTES; ++byte_offset) {
            bytes[used++] = (uint8_t)(bits >> (8U * byte_offset));
        }
        if (used == sizeof bytes) {
            const sxml_status written = sxml_output_stream_write(stream,
                (sxml_byte_view){.bytes = bytes, .byte_count = used});
            if (written != SXML_STATUS_OK) {
                return written;
            }
            used = 0;
        }
    }
}
