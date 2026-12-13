#include "sxml/storage.h"

#include <stdalign.h>

struct sxml_storage_reader {
    sxml_storage_source source;
    sxml_allocator allocator;
    size_t maximum_bytes;
    sxml_storage_range range;
    size_t copied;
    uint64_t ticket;
    uint8_t *buffer;
    sxml_storage_loan loan;
    bool started;
    bool ready;
};

static bool valid_source(sxml_storage_source source) {
    const sxml_storage_source_operations *ops = source.operations;
    return source.generation != 0 && ops != NULL && ops->read != NULL &&
        ((ops->retain == NULL) == (ops->release == NULL)) &&
        ((ops->borrow == NULL) == (ops->return_loan == NULL));
}

sxml_status sxml_storage_reader_create(sxml_allocator allocator,
                                       const sxml_storage_reader_configuration *configuration,
                                       sxml_storage_reader **reader) {
    if (reader == NULL || configuration == NULL || !valid_source(configuration->source)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_storage_source source = configuration->source;
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_storage_reader),
            .alignment = alignof(sxml_storage_reader)}, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_storage_reader *created = memory;
    *created = (sxml_storage_reader){.source = source, .allocator = allocator,
        .maximum_bytes = configuration->maximum_bytes};
    if (source.operations->retain != NULL) {
        source.operations->retain(source.state);
    }
    *reader = created;
    return SXML_STATUS_OK;
}

void sxml_storage_reader_clear(sxml_storage_reader *reader) {
    if (reader == NULL) {
        return;
    }
    const sxml_storage_source source = reader->source;
    if (reader->ticket != 0) {
        source.operations->cancel(source.state, reader->ticket);
    }
    if (reader->loan.bytes.bytes != NULL) {
        source.operations->return_loan(source.state, reader->loan);
    }
    sxml_allocator_release(reader->allocator, reader->buffer);
    reader->range = (sxml_storage_range){0};
    reader->copied = 0;
    reader->ticket = 0;
    reader->buffer = NULL;
    reader->loan = (sxml_storage_loan){0};
    reader->started = false;
    reader->ready = false;
}

void sxml_storage_reader_destroy(sxml_storage_reader *reader) {
    if (reader == NULL) {
        return;
    }
    sxml_storage_reader_clear(reader);
    const sxml_storage_source source = reader->source;
    if (source.operations->release != NULL) {
        source.operations->release(source.state);
    }
    sxml_allocator_release(reader->allocator, reader);
}

sxml_status sxml_storage_reader_begin(sxml_storage_reader *reader, sxml_storage_range range) {
    if (reader == NULL || reader->started) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (range.offset > reader->source.byte_count ||
        range.byte_count > reader->source.byte_count - range.offset) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    if (range.byte_count > reader->maximum_bytes) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    reader->range = range;
    reader->started = true;
    reader->ready = range.byte_count == 0;
    return SXML_STATUS_OK;
}

static sxml_status start_read(sxml_storage_reader *reader) {
    const sxml_storage_source source = reader->source;
    if (source.operations->borrow != NULL) {
        sxml_storage_loan loan = {0};
        const sxml_status status = source.operations->borrow(source.state, reader->range, &loan);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (loan.bytes.bytes != NULL) {
            if (loan.bytes.byte_count != reader->range.byte_count) {
                source.operations->return_loan(source.state, loan);
                return SXML_STATUS_INPUT_OUTPUT_FAILED;
            }
            reader->loan = loan;
            reader->ready = true;
            return SXML_STATUS_OK;
        }
        if (loan.bytes.byte_count != 0 || loan.token != NULL) {
            return SXML_STATUS_INPUT_OUTPUT_FAILED;
        }
    }
    void *buffer = NULL;
    const sxml_status status = sxml_allocator_allocate(reader->allocator,
        (sxml_allocation_request){.byte_count = reader->range.byte_count,
            .alignment = alignof(max_align_t)}, &buffer);
    if (status == SXML_STATUS_OK) {
        reader->buffer = buffer;
    }
    return status;
}

static sxml_status poll_copy(sxml_storage_reader *reader) {
    const sxml_storage_source source = reader->source;
    while (reader->copied < reader->range.byte_count) {
        const size_t remaining = reader->range.byte_count - reader->copied;
        sxml_storage_read_reply reply = {0};
        const uint64_t ticket = reader->ticket;
        reader->ticket = 0;
        const sxml_status status = source.operations->read(source.state,
            (sxml_storage_read_request){
                .offset = reader->range.offset + reader->copied,
                .destination = {.bytes = reader->buffer + reader->copied, .byte_count = remaining},
                .ticket = ticket},
            &reply);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (reply.pending_ticket != 0 && source.operations->cancel != NULL) {
            reader->ticket = reply.pending_ticket;
            return reply.byte_count == 0 ? SXML_STATUS_OK : SXML_STATUS_INPUT_OUTPUT_FAILED;
        }
        if (reply.pending_ticket != 0 || reply.byte_count == 0 || reply.byte_count > remaining) {
            return SXML_STATUS_INPUT_OUTPUT_FAILED;
        }
        reader->copied += reply.byte_count;
    }
    reader->ready = true;
    return SXML_STATUS_OK;
}

sxml_status sxml_storage_reader_poll(sxml_storage_reader *reader, sxml_storage_read_result *result) {
    if (reader == NULL || result == NULL || !reader->started) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = SXML_STATUS_OK;
    if (!reader->ready && reader->buffer == NULL) {
        status = start_read(reader);
    }
    if (status == SXML_STATUS_OK && !reader->ready) {
        status = poll_copy(reader);
    }
    if (status != SXML_STATUS_OK) {
        sxml_storage_reader_clear(reader);
        return status;
    }
    *result = (sxml_storage_read_result){.is_ready = reader->ready};
    if (reader->ready) {
        result->bytes = reader->loan.bytes.bytes != NULL ? reader->loan.bytes :
            (sxml_byte_view){.bytes = reader->buffer, .byte_count = reader->range.byte_count};
    }
    return SXML_STATUS_OK;
}

struct sxml_storage_writer {
    sxml_allocator allocator;
    sxml_storage_sink sink;
    uint64_t maximum_bytes;
    uint64_t byte_count;
    sxml_storage_publication outcome;
    bool finished;
};

sxml_status sxml_storage_writer_create(sxml_allocator allocator,
                                       const sxml_storage_writer_configuration *configuration,
                                       sxml_storage_writer **writer) {
    if (writer == NULL || configuration == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_storage_sink sink = configuration->sink;
    const sxml_storage_sink_operations *ops = sink.operations;
    if (ops == NULL || ops->append == NULL || ops->publish == NULL || ops->close == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_storage_writer),
            .alignment = alignof(sxml_storage_writer)}, &memory);
    if (status == SXML_STATUS_OK) {
        sxml_storage_writer *created = memory;
        *created = (sxml_storage_writer){.allocator = allocator, .sink = sink,
            .maximum_bytes = configuration->maximum_bytes};
        *writer = created;
    }
    return status;
}

static sxml_status append(void *state, sxml_byte_view bytes) {
    sxml_storage_writer *writer = state;
    if (writer->finished) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (bytes.byte_count > writer->maximum_bytes - writer->byte_count) {
        writer->finished = true;
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    const sxml_status status = writer->sink.operations->append(writer->sink.state, bytes);
    if (status == SXML_STATUS_OK) {
        writer->byte_count += bytes.byte_count;
    } else {
        writer->finished = true;
    }
    return status;
}

sxml_output_stream sxml_storage_writer_output(sxml_storage_writer *writer) {
    static const sxml_output_stream_operations operations = {.write = append};
    return writer == NULL ? (sxml_output_stream){0} :
        (sxml_output_stream){.state = writer, .operations = &operations};
}

sxml_status sxml_storage_writer_publish(sxml_storage_writer *writer,
                                        sxml_storage_publish_request request,
                                        sxml_storage_publication *outcome) {
    if (writer == NULL || writer->finished || outcome == NULL || request.new_generation == 0 ||
        request.new_generation == request.expected_generation) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    writer->finished = true;
    writer->outcome = SXML_STORAGE_PUBLICATION_UNKNOWN;
    const sxml_status status = writer->sink.operations->publish(writer->sink.state, request,
                                                                &writer->outcome);
    *outcome = writer->outcome;
    return status;
}

void sxml_storage_writer_destroy(sxml_storage_writer *writer) {
    if (writer == NULL) {
        return;
    }
    writer->sink.operations->close(writer->sink.state, writer->outcome);
    sxml_allocator_release(writer->allocator, writer);
}
