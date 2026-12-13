#ifndef SXML_STORAGE_H
#define SXML_STORAGE_H

#include "sxml/memory.h"
#include "sxml/serialize.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Positioned storage for immutable snapshots. A generation identifies a
 * particular set of bytes within a host's store. Its extent and contents
 * cannot change until the last reader releases it. A read-only descriptor
 * alone does not satisfy this contract.
 *
 * The host owns resolution, I/O, and publication. Storage does not define
 * an image format. Use a sequential byte reader for streaming XML.
 */

typedef struct sxml_storage_range {
    uint64_t offset;
    size_t byte_count;
} sxml_storage_range;

typedef struct sxml_storage_read_reply {
    /* A nonzero prefix copied into this call's destination, or zero with a
       nonzero pending ticket. Zero in both fields means premature EOF. */
    size_t byte_count;
    uint64_t pending_ticket;
} sxml_storage_read_reply;

typedef struct sxml_storage_read_request {
    /* Where in the source to start copying. */
    uint64_t offset;
    /* Borrowed for the call only; at most destination.byte_count bytes. */
    sxml_memory_view destination;
    /* The pending ticket of the previous reply for this range, or zero. */
    uint64_t ticket;
} sxml_storage_read_request;

typedef struct sxml_storage_loan {
    sxml_byte_view bytes;
    void *token;
} sxml_storage_loan;

typedef struct sxml_storage_source_operations {
    /* Optional paired operations. When absent, the caller keeps the source
       and all of its state alive until every reader is destroyed. */
    void (*retain)(void *state);
    void (*release)(void *state);
    /* Copies at most destination.byte_count bytes. A pending reply copies
       none and must not keep the destination address. On the next call the
       reader supplies the ticket and the same remaining range. Returning an
       error consumes the supplied ticket. A synchronous host can always
       return immediately and need not implement cancel. */
    sxml_status (*read)(void *state, sxml_storage_read_request request,
                        sxml_storage_read_reply *reply);
    void (*cancel)(void *state, uint64_t ticket);
    /* Optional paired operations. A successful loan covers the complete
       range and stays valid until returned. A null empty view declines the
       loan and requests a copying read. A failure is an I/O failure, not a
       decline. The loan is returned with its original token. */
    sxml_status (*borrow)(void *state, sxml_storage_range range, sxml_storage_loan *loan);
    void (*return_loan)(void *state, sxml_storage_loan loan);
} sxml_storage_source_operations;

typedef struct sxml_storage_source {
    void *state;
    const sxml_storage_source_operations *operations;
    uint64_t generation;
    uint64_t byte_count;
} sxml_storage_source;

typedef struct sxml_storage_reader sxml_storage_reader;

typedef struct sxml_storage_reader_configuration {
    /* Copied into the reader; see sxml_storage_source_operations for how
       long its state must live. */
    sxml_storage_source source;
    /* Most bytes one range may span, copied or borrowed. */
    size_t maximum_bytes;
} sxml_storage_reader_configuration;

typedef struct sxml_storage_read_result {
    bool is_ready;
    sxml_byte_view bytes;
} sxml_storage_read_result;

/*
 * A reader has one range in progress or leased at a time. The bound counts
 * copied and borrowed payloads equally. It does not include bookkeeping.
 * Clears and destroys cancel pending tickets and return any borrowed view.
 * A ready view is valid until the reader is cleared or destroyed.
 *
 * Begin checks the range and the bound without reading the source. Poll
 * returns SXML_STATUS_OK with is_ready false when work is pending. A
 * terminal failure clears the operation and leaves result untouched.
 * Readers are driven by one thread at a time. Distinct readers can share
 * a source if the host supports their combined concurrency.
 */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_reader_create(
    sxml_allocator allocator, const sxml_storage_reader_configuration *configuration,
    sxml_storage_reader **reader);
SXML_EXPORT void sxml_storage_reader_destroy(sxml_storage_reader *reader);
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_reader_begin(sxml_storage_reader *reader,
                                                               sxml_storage_range range);
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_reader_poll(sxml_storage_reader *reader,
                                                              sxml_storage_read_result *result);
SXML_EXPORT void sxml_storage_reader_clear(sxml_storage_reader *reader);

/* Publication and durability are distinct. A host whose acknowledgement
   failed after the publication point reports UNKNOWN unless it can resolve
   the outcome. A published generation must never be destroyed as staging. */
typedef enum sxml_storage_publication {
    SXML_STORAGE_NOT_PUBLISHED,
    SXML_STORAGE_PUBLISHED,
    SXML_STORAGE_CONFLICT,
    SXML_STORAGE_PUBLICATION_UNKNOWN,
} sxml_storage_publication;

typedef struct sxml_storage_publish_request {
    /* Zero means the destination is absent. */
    uint64_t expected_generation;
    uint64_t new_generation;
} sxml_storage_publish_request;

typedef struct sxml_storage_sink_operations {
    /* Append the complete span to private staging, or fail the stage.
       The view is borrowed only for this call. */
    sxml_status (*append)(void *state, sxml_byte_view bytes);
    /* Compare and publish atomically according to the host store's
       contract. Set outcome even on a failure after the publication
       point. If durability is requested it is part of the host's
       staging configuration, not implied by this interface. */
    sxml_status (*publish)(void *state, sxml_storage_publish_request request,
                           sxml_storage_publication *outcome);
    /* Disposes of the staging handle. An unknown publication must leave
       any possibly published generation intact. */
    void (*close)(void *state, sxml_storage_publication outcome);
} sxml_storage_sink_operations;

typedef struct sxml_storage_sink {
    void *state;
    const sxml_storage_sink_operations *operations;
} sxml_storage_sink;

typedef struct sxml_storage_writer sxml_storage_writer;

typedef struct sxml_storage_writer_configuration {
    /* The staging handle, owned by the writer once creation succeeds. */
    sxml_storage_sink sink;
    /* Most bytes the stage may receive; a longer write poisons it. */
    uint64_t maximum_bytes;
} sxml_storage_writer_configuration;

/* Owns the staging handle only on success. A write failure poisons the
   stage. Publish is attempted at most once and reports a conflict as a
   successful operation with the corresponding outcome. Always destroy
   the writer. Closing without publishing discards private staging. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_writer_create(
    sxml_allocator allocator, const sxml_storage_writer_configuration *configuration,
    sxml_storage_writer **writer);
SXML_EXPORT sxml_output_stream sxml_storage_writer_output(sxml_storage_writer *writer);
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_writer_publish(
    sxml_storage_writer *writer, sxml_storage_publish_request request,
    sxml_storage_publication *outcome);
SXML_EXPORT void sxml_storage_writer_destroy(sxml_storage_writer *writer);

/*
 * Adapter between a caller-selected little-endian signed 64-bit section
 * and ordinary XDM integer sequences. The section contains no header.
 * Reads and decoding use a caller-bounded window and private packed
 * output, so the resulting XDM value borrows no storage handles.
 */
typedef struct sxml_storage_integer_import sxml_storage_integer_import;

typedef struct sxml_storage_integer_result {
    bool is_ready;
    /* Owned when is_ready is true. Release with sxml_sequence_release. */
    sxml_sequence sequence;
} sxml_storage_integer_result;

typedef struct sxml_storage_integer_import_configuration {
    /* The processor item heap; must outlive the import. */
    sxml_item_heap *heap;
    sxml_storage_source source;
    /* The 64-bit byte extent; must contain complete values and fit the
       item heap's limits. */
    sxml_storage_range range;
    /* Most bytes read at once; must hold at least one value. */
    size_t window_bytes;
} sxml_storage_integer_import_configuration;

/* The allocator must outlive the import. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_integer_import_create(
    sxml_allocator allocator, const sxml_storage_integer_import_configuration *configuration,
    sxml_storage_integer_import **import);
/* On completion the import transfers the sequence once. An I/O failure
   also ends the import. Destroy it in either case. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_integer_import_poll(
    sxml_storage_integer_import *import, sxml_storage_integer_result *result);
SXML_EXPORT void sxml_storage_integer_import_destroy(sxml_storage_integer_import *import);

/* Writes a headerless section of signed 64-bit integers. Other XDM items,
   including integers outside this range, fail after any already-written
   prefix. A caller staging an image must discard that stage on error. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_storage_write_integers(
    sxml_sequence sequence, sxml_output_stream stream, sxml_error_record *error_record);

#ifdef __cplusplus
}
#endif

#endif
