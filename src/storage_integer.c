#include "sxml/storage.h"

#include "xdm_internal.h"

#include <stdalign.h>

enum { INTEGER_BYTES = 8 };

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

static int64_t decode_integer(const uint8_t bytes[static INTEGER_BYTES]) {
    uint64_t bits = 0;
    for (unsigned i = 0; i < INTEGER_BYTES; ++i) {
        bits |= (uint64_t)bytes[i] << (8U * i);
    }
    return bits <= INT64_MAX ? (int64_t)bits : -1 - (int64_t)~bits;
}

sxml_status sxml_storage_integer_import_create(
    sxml_allocator allocator, sxml_item_heap *heap, sxml_storage_source source,
    sxml_storage_range range, size_t window_bytes, sxml_storage_integer_import **import) {
    if (heap == NULL || import == NULL || range.byte_count % INTEGER_BYTES != 0 ||
        window_bytes < INTEGER_BYTES) {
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
        .window_bytes = window_bytes - window_bytes % INTEGER_BYTES, .sequence = sxml_sequence_empty()};
    status = sxml_storage_reader_create(allocator, source, created->window_bytes, &created->reader);
    if (status == SXML_STATUS_OK && range.byte_count / INTEGER_BYTES >= 2) {
        status = sxml_sequence_allocate_packed_integers(heap, range.byte_count / INTEGER_BYTES,
            &created->sequence, &created->values);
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

static sxml_status poll_window(sxml_storage_integer_import *import, bool *pending) {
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
    *pending = !read.is_ready;
    if (*pending) {
        return SXML_STATUS_OK;
    }
    int64_t *values = import->values == NULL ? &import->single : import->values;
    for (size_t i = 0; i < read.bytes.byte_count; i += INTEGER_BYTES) {
        values[import->position++] = decode_integer(read.bytes.bytes + i);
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
        bool pending;
        const sxml_status status = poll_window(import, &pending);
        if (status != SXML_STATUS_OK) {
            import->finished = true;
            return status;
        }
        if (pending) {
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
        for (unsigned i = 0; i < INTEGER_BYTES; ++i) {
            bytes[used++] = (uint8_t)(bits >> (8U * i));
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
