#include "sxml/storage.h"
#include "sxml/processor.h"
#include "sxml/xquery.h"
#include "test_runner.h"

#include <string.h>

typedef struct source_state {
    size_t owners;
    size_t reads;
    size_t returned;
    uint64_t cancelled;
    bool offers_loan;
    bool pending;
    bool eof;
    bool bad_reply;
} source_state;

static const uint8_t input[] = "abcdef";

static void retain(void *state) {
    ((source_state *)state)->owners += 1;
}

static void release(void *state) {
    ((source_state *)state)->owners -= 1;
}

static sxml_status read_range(void *state, sxml_storage_read_request request,
                               sxml_storage_read_reply *reply) {
    const uint64_t offset = request.offset;
    const sxml_memory_view destination = request.destination;
    const uint64_t ticket = request.ticket;
    source_state *source = state;
    source->reads += 1;
    if (source->eof) {
        return SXML_STATUS_OK;
    }
    if ((source->pending || source->bad_reply) && ticket == 0) {
        reply->pending_ticket = 21;
        if (source->bad_reply) {
            reply->byte_count = 1;
        }
        return SXML_STATUS_OK;
    }
    if (ticket != 0 && ticket != 21) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    const size_t count = destination.byte_count < 2 ? destination.byte_count : 2;
    memcpy(destination.bytes, input + offset, count);
    reply->byte_count = count;
    source->pending = false;
    return SXML_STATUS_OK;
}

static void cancel(void *state, uint64_t ticket) {
    ((source_state *)state)->cancelled = ticket;
}

static sxml_status borrow(void *state, sxml_storage_range range, sxml_storage_loan *loan) {
    if (((source_state *)state)->offers_loan) {
        *loan = (sxml_storage_loan){.bytes = {.bytes = input + range.offset, .byte_count = range.byte_count},
            .token = state};
    }
    return SXML_STATUS_OK;
}

static void return_loan(void *state, sxml_storage_loan loan) {
    if (loan.token == state) {
        ((source_state *)state)->returned += 1;
    }
}

static const sxml_storage_source_operations source_operations = {
    .retain = retain, .release = release, .read = read_range, .cancel = cancel,
    .borrow = borrow, .return_loan = return_loan,
};

static void bounded_copy_and_resume(sxml_test_state *test) {
    source_state state = {.pending = true};
    sxml_storage_reader *reader = NULL;
    const sxml_storage_source source = {.state = &state, .operations = &source_operations,
        .generation = 7, .byte_count = sizeof(input) - 1};
    SXML_TEST_REQUIRE(test, sxml_storage_reader_create(sxml_default_allocator(),
        &(sxml_storage_reader_configuration){.source = source, .maximum_bytes = 4}, &reader)
        == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, state.owners == 1);
    SXML_TEST_EXPECT(test, sxml_storage_reader_begin(reader,
        (sxml_storage_range){.offset = UINT64_MAX, .byte_count = 2}) == SXML_STATUS_INDEX_OUT_OF_RANGE);
    SXML_TEST_EXPECT(test, sxml_storage_reader_begin(reader,
        (sxml_storage_range){.byte_count = 5}) == SXML_STATUS_LIMIT_EXCEEDED);
    SXML_TEST_EXPECT(test, state.reads == 0);
    SXML_TEST_EXPECT(test, sxml_storage_reader_begin(reader,
        (sxml_storage_range){.offset = 1, .byte_count = 4}) == SXML_STATUS_OK);
    sxml_storage_read_result result = {0};
    SXML_TEST_EXPECT(test, sxml_storage_reader_poll(reader, &result) == SXML_STATUS_OK && !result.is_ready);
    SXML_TEST_EXPECT(test, sxml_storage_reader_poll(reader, &result) == SXML_STATUS_OK && result.is_ready &&
        sxml_byte_view_equals(result.bytes, SXML_BYTE_VIEW_FROM_LITERAL("bcde")));
    SXML_TEST_EXPECT(test, state.reads == 3 && state.cancelled == 0);
    sxml_storage_reader_clear(reader);
    state.eof = true;
    SXML_TEST_EXPECT(test, sxml_storage_reader_begin(reader,
        (sxml_storage_range){.offset = 2, .byte_count = 2}) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, sxml_storage_reader_poll(reader, &result) == SXML_STATUS_INPUT_OUTPUT_FAILED);
    state.eof = false;
    state.pending = true;
    SXML_TEST_EXPECT(test, sxml_storage_reader_begin(reader,
        (sxml_storage_range){.offset = 2, .byte_count = 2}) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, sxml_storage_reader_poll(reader, &result) == SXML_STATUS_OK && !result.is_ready);
    sxml_storage_reader_destroy(reader);
    SXML_TEST_EXPECT(test, state.owners == 0 && state.cancelled == 21);
}

static void loan_and_failed_pending_reply(sxml_test_state *test) {
    source_state state = {.offers_loan = true};
    sxml_storage_reader *reader = NULL;
    const sxml_storage_source source = {.state = &state, .operations = &source_operations,
        .generation = 2, .byte_count = sizeof(input) - 1};
    SXML_TEST_REQUIRE(test, sxml_storage_reader_create(sxml_default_allocator(),
        &(sxml_storage_reader_configuration){.source = source, .maximum_bytes = 8}, &reader)
        == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, sxml_storage_reader_begin(reader,
        (sxml_storage_range){.offset = 2, .byte_count = 2}) == SXML_STATUS_OK);
    sxml_storage_read_result result = {0};
    SXML_TEST_EXPECT(test, sxml_storage_reader_poll(reader, &result) == SXML_STATUS_OK &&
        result.is_ready && result.bytes.bytes == input + 2 && state.reads == 0);
    sxml_storage_reader_clear(reader);
    SXML_TEST_EXPECT(test, state.returned == 1);
    state.offers_loan = false;
    state.bad_reply = true;
    SXML_TEST_EXPECT(test, sxml_storage_reader_begin(reader,
        (sxml_storage_range){.offset = 2, .byte_count = 2}) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, sxml_storage_reader_poll(reader, &result) == SXML_STATUS_INPUT_OUTPUT_FAILED);
    sxml_storage_reader_destroy(reader);
    SXML_TEST_EXPECT(test, state.returned == 1 && state.owners == 0 && state.cancelled == 21);
}

typedef struct sink_state {
    size_t written;
    size_t publications;
    sxml_storage_publication answer;
    sxml_storage_publication closed;
} sink_state;

static sxml_status append(void *state, sxml_byte_view bytes) {
    ((sink_state *)state)->written += bytes.byte_count;
    return SXML_STATUS_OK;
}

static sxml_status publish(void *state, sxml_storage_publish_request request,
                           sxml_storage_publication *outcome) {
    sink_state *sink = state;
    sink->publications += 1;
    if (request.expected_generation != 1 || request.new_generation != 2) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *outcome = sink->answer;
    return sink->answer == SXML_STORAGE_PUBLICATION_UNKNOWN
        ? SXML_STATUS_INPUT_OUTPUT_FAILED : SXML_STATUS_OK;
}

static void close_sink(void *state, sxml_storage_publication outcome) {
    ((sink_state *)state)->closed = outcome;
}

static void private_writer(sxml_test_state *test) {
    const sxml_storage_sink_operations operations = {
        .append = append, .publish = publish, .close = close_sink,
    };
    const sxml_storage_publish_request request = {.expected_generation = 1, .new_generation = 2};
    sink_state state = {.answer = SXML_STORAGE_PUBLICATION_UNKNOWN};
    const sxml_storage_sink sink = {.state = &state, .operations = &operations};
    sxml_storage_writer *writer = NULL;
    SXML_TEST_REQUIRE(test, sxml_storage_writer_create(sxml_default_allocator(),
        &(sxml_storage_writer_configuration){.sink = sink, .maximum_bytes = 4}, &writer)
        == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, sxml_output_stream_write(sxml_storage_writer_output(writer),
        SXML_BYTE_VIEW_FROM_LITERAL("data")) == SXML_STATUS_OK && state.written == 4);
    sxml_storage_publication outcome = SXML_STORAGE_NOT_PUBLISHED;
    SXML_TEST_EXPECT(test, sxml_storage_writer_publish(writer, request, &outcome) == SXML_STATUS_INPUT_OUTPUT_FAILED);
    SXML_TEST_EXPECT(test, outcome == SXML_STORAGE_PUBLICATION_UNKNOWN);
    SXML_TEST_EXPECT(test, sxml_storage_writer_publish(writer, request, &outcome) == SXML_STATUS_INVALID_ARGUMENT);
    sxml_storage_writer_destroy(writer);
    SXML_TEST_EXPECT(test, state.closed == SXML_STORAGE_PUBLICATION_UNKNOWN && state.publications == 1);

    SXML_TEST_REQUIRE(test, sxml_storage_writer_create(sxml_default_allocator(),
        &(sxml_storage_writer_configuration){.sink = sink, .maximum_bytes = 2}, &writer)
        == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, sxml_output_stream_write(sxml_storage_writer_output(writer),
        SXML_BYTE_VIEW_FROM_LITERAL("data")) == SXML_STATUS_LIMIT_EXCEEDED);
    SXML_TEST_EXPECT(test, sxml_storage_writer_publish(writer, request, &outcome) == SXML_STATUS_INVALID_ARGUMENT);
    sxml_storage_writer_destroy(writer);
    SXML_TEST_EXPECT(test, state.closed == SXML_STORAGE_NOT_PUBLISHED && state.publications == 1);
}

typedef struct integer_source {
    sxml_byte_view bytes;
    bool waits;
} integer_source;

static sxml_status read_integer_bytes(void *state, sxml_storage_read_request request,
                                       sxml_storage_read_reply *reply) {
    integer_source *source = state;
    if (source->waits && request.ticket == 0) {
        reply->pending_ticket = 1;
        return SXML_STATUS_OK;
    }
    source->waits = false;
    memcpy(request.destination.bytes, source->bytes.bytes + request.offset, request.destination.byte_count);
    reply->byte_count = request.destination.byte_count;
    return SXML_STATUS_OK;
}

static void cancel_integer_read(void *state, uint64_t ticket) {
    (void)state;
    (void)ticket;
}

static void integer_section_round_trip(sxml_test_state *test) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = NULL;
    SXML_TEST_REQUIRE(test, sxml_processor_create(allocator,
        &(sxml_processor_configuration){.allocator = allocator}, &processor) == SXML_STATUS_OK);
    sxml_item_heap *heap = sxml_processor_get_item_heap(processor);
    sxml_output_buffer *buffer = NULL;
    SXML_TEST_REQUIRE(test, sxml_output_buffer_create(allocator,
        &(sxml_output_buffer_configuration){.allocator = allocator}, &buffer) == SXML_STATUS_OK);

    const int64_t values[] = {INT64_MIN, 0, INT64_MAX, -97};
    const sxml_item items[] = {
        sxml_atomic_item_from_integer(values[0]), sxml_atomic_item_from_integer(values[1]),
        sxml_atomic_item_from_integer(values[2]), sxml_atomic_item_from_integer(values[3]),
    };
    sxml_sequence sequence;
    SXML_TEST_REQUIRE(test, sxml_sequence_make_vector(heap,
        (sxml_item_view){.items = items, .item_count = SXML_TEST_COUNT(items)}, &sequence) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(test, sxml_storage_write_integers(sequence, sxml_output_buffer_as_output_stream(buffer),
        NULL) == SXML_STATUS_OK);
    sxml_sequence_release(sequence);
    const sxml_byte_view encoded = sxml_output_buffer_get_bytes(buffer);
    SXML_TEST_REQUIRE(test, encoded.byte_count == 32);
    SXML_TEST_EXPECT(test, encoded.bytes[0] == 0 && encoded.bytes[7] == 128 && encoded.bytes[16] == 255);

    static const sxml_storage_source_operations operations = {
        .read = read_integer_bytes, .cancel = cancel_integer_read,
    };
    integer_source state = {.bytes = encoded, .waits = true};
    sxml_storage_integer_import *import = NULL;
    SXML_TEST_REQUIRE(test, sxml_storage_integer_import_create(allocator,
        &(sxml_storage_integer_import_configuration){
            .heap = heap,
            .source = {.state = &state, .operations = &operations, .generation = 1,
                .byte_count = encoded.byte_count},
            .range = {.byte_count = encoded.byte_count},
            .window_bytes = 8},
        &import) == SXML_STATUS_OK);
    sxml_storage_integer_result result;
    SXML_TEST_EXPECT(test, sxml_storage_integer_import_poll(import, &result) == SXML_STATUS_OK && !result.is_ready);
    SXML_TEST_REQUIRE(test, sxml_storage_integer_import_poll(import, &result) == SXML_STATUS_OK && result.is_ready);
    sxml_storage_integer_import_destroy(import);
    sxml_output_buffer_destroy(buffer);
    for (size_t value_index = 0; value_index < SXML_TEST_COUNT(values); ++value_index) {
        sxml_item item;
        SXML_TEST_REQUIRE(test, sxml_sequence_get_item(result.sequence,
            (sxml_item_request){.item_index = value_index}, &item) == SXML_STATUS_OK);
        sxml_atomic_datum datum;
        SXML_TEST_EXPECT(test, sxml_atomic_item_get_datum(item, &datum) == SXML_STATUS_OK &&
            datum.datum_kind == SXML_DATUM_KIND_INTEGER && datum.datum_details.integer == values[value_index]);
    }
    /* The imported value is an ordinary XDM sequence. Exercise the
       register evaluator with it after the storage handle is gone. */
    sxml_xquery_query *query = NULL;
    SXML_TEST_REQUIRE(test, sxml_xquery_query_create(allocator, &(sxml_xquery_query_configuration){
        .processor = processor, .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
            "declare variable $v as xs:integer* external; count($v[. mod 97 = 0])")}, &query) == SXML_STATUS_OK);
    sxml_name_identifier name;
    SXML_TEST_REQUIRE(test, sxml_name_pool_intern_name(sxml_processor_get_name_pool(processor),
        &(sxml_name_request){.local_name = SXML_BYTE_VIEW_FROM_LITERAL("v")}, &name) == SXML_STATUS_OK);
    const sxml_variable_binding binding = {.variable_name = name, .value = result.sequence};
    sxml_sequence evaluated;
    SXML_TEST_REQUIRE(test, sxml_xquery_query_evaluate(query, &(sxml_xquery_evaluation_request){
        .dynamic_context.variable_bindings = {.variable_bindings = &binding, .variable_binding_count = 1}},
        &evaluated) == SXML_STATUS_OK);
    sxml_item item;
    sxml_atomic_datum datum;
    SXML_TEST_EXPECT(test, sxml_sequence_get_item(evaluated, (sxml_item_request){0}, &item) == SXML_STATUS_OK &&
        sxml_atomic_item_get_datum(item, &datum) == SXML_STATUS_OK &&
        datum.datum_kind == SXML_DATUM_KIND_INTEGER && datum.datum_details.integer == 2);
    sxml_sequence_release(evaluated);
    sxml_xquery_query_destroy(query);
    sxml_sequence_release(result.sequence);
    sxml_processor_destroy(processor);
}

int main(int argc, char **argv) {
    static const sxml_test_case cases[] = {
        {.name = "bounded_copy_and_resume", .function = bounded_copy_and_resume},
        {.name = "loan_and_failed_pending_reply", .function = loan_and_failed_pending_reply},
        {.name = "private_writer", .function = private_writer},
        {.name = "integer_section_round_trip", .function = integer_section_round_trip},
    };
    return sxml_test_run_suite(
        &(sxml_test_suite){.name = "storage", .cases = cases, .case_count = SXML_TEST_COUNT(cases)},
        (sxml_test_command_line){.argument_count = argc, .arguments = argv});
}
