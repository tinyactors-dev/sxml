#pragma once

/*
 * Streaming POSIX ustar tar reader and writer (docs/BUNDLES.md).
 *
 * Composes directly over sxml_byte_reader (pull) and sxml_output_stream (push)
 * with bounded working memory and zero seeking.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/view.h"

enum {
    SXML_TAR_BLOCK_BYTE_COUNT = 512U,
    SXML_TAR_MAX_PATH_BYTE_COUNT = 256U,
};

/* ----------------------------------------------------------- Tar writer */

typedef struct sxml_tar_writer sxml_tar_writer;

typedef struct sxml_tar_writer_configuration {
    sxml_allocator allocator;
    sxml_output_stream downstream;
} sxml_tar_writer_configuration;

typedef struct sxml_tar_entry_write {
    sxml_byte_view path;
    sxml_byte_view content;
} sxml_tar_entry_write;

SXML_NODISCARD sxml_status sxml_tar_writer_create(
    const sxml_tar_writer_configuration *configuration, sxml_tar_writer **writer);
void sxml_tar_writer_destroy(sxml_tar_writer *writer);
SXML_NODISCARD sxml_status sxml_tar_writer_write_entry(sxml_tar_writer *writer,
                                                       const sxml_tar_entry_write *entry);
SXML_NODISCARD sxml_status sxml_tar_writer_finish(sxml_tar_writer *writer);

/* ----------------------------------------------------------- Tar reader */

typedef struct sxml_tar_reader sxml_tar_reader;

typedef struct sxml_tar_reader_configuration {
    sxml_allocator allocator;
    sxml_byte_reader upstream;
} sxml_tar_reader_configuration;

typedef struct sxml_tar_entry_header {
    /* Borrowed from the reader; valid until the next sxml_tar_reader_next call. */
    sxml_byte_view path;
    size_t byte_count;
    /* Byte offset of the entry payload from the start of the uncompressed tar
       stream (enables zero-copy slicing when backed by a memory view). */
    size_t data_offset;
    uint8_t type_flag;
} sxml_tar_entry_header;

typedef struct sxml_tar_next_result {
    uint32_t has_entry;
    sxml_tar_entry_header header;
} sxml_tar_next_result;

SXML_NODISCARD sxml_status sxml_tar_reader_create(
    const sxml_tar_reader_configuration *configuration, sxml_tar_reader **reader);
void sxml_tar_reader_destroy(sxml_tar_reader *reader);
SXML_NODISCARD sxml_status sxml_tar_reader_next(sxml_tar_reader *reader,
                                                sxml_tar_next_result *result);
/* Returns a byte reader bounded to the current entry's remaining payload bytes. */
sxml_byte_reader sxml_tar_reader_entry_reader(sxml_tar_reader *reader);
/* Discards any unread bytes and block padding of the current entry. */
SXML_NODISCARD sxml_status sxml_tar_reader_skip_entry(sxml_tar_reader *reader);
