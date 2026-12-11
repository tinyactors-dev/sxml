#pragma once

/*
 * Streaming RFC 1952 gzip framing and byte-reader adapters over incremental
 * DEFLATE (src/deflate_internal.h, docs/BUNDLES.md).
 *
 * All readers implement sxml_byte_reader (pull) and all writers implement
 * sxml_output_stream (push) for Go io.Pipe-style stream composition.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/view.h"

/* Standard IEEE 802.3 / ISO 3309 CRC-32 (RFC 1952, section 8).
   Pass 0 as current for the initial call; feed subsequent chunks with the
   returned value. */
uint32_t sxml_crc32_update(uint32_t current, sxml_byte_view bytes);

/* ----------------------------------------------------- Byte-view reader */

/* Turns a borrowed sxml_byte_view into a sxml_byte_reader (zero allocation). */
typedef struct sxml_byte_view_reader {
    sxml_byte_view view;
    size_t offset;
} sxml_byte_view_reader;

sxml_byte_reader sxml_byte_view_reader_as_byte_reader(sxml_byte_view_reader *reader);

/* ------------------------------------------------------- Gzip push writer */

typedef struct sxml_gzip_writer sxml_gzip_writer;

typedef struct sxml_gzip_writer_configuration {
    sxml_allocator allocator;
    sxml_output_stream downstream;
} sxml_gzip_writer_configuration;

SXML_NODISCARD sxml_status sxml_gzip_writer_create(
    const sxml_gzip_writer_configuration *configuration, sxml_gzip_writer **writer);
void sxml_gzip_writer_destroy(sxml_gzip_writer *writer);
sxml_output_stream sxml_gzip_writer_as_output_stream(sxml_gzip_writer *writer);
SXML_NODISCARD sxml_status sxml_gzip_writer_write(sxml_gzip_writer *writer, sxml_byte_view bytes);
SXML_NODISCARD sxml_status sxml_gzip_writer_finish(sxml_gzip_writer *writer);

/* ------------------------------------------------------- Gzip pull reader */

typedef struct sxml_gzip_reader sxml_gzip_reader;

typedef struct sxml_gzip_reader_configuration {
    sxml_allocator allocator;
    sxml_byte_reader upstream;
    /* Maximum total uncompressed output bytes; 0 means unbounded (SIZE_MAX). */
    size_t maximum_output_byte_count;
} sxml_gzip_reader_configuration;

SXML_NODISCARD sxml_status sxml_gzip_reader_create(
    const sxml_gzip_reader_configuration *configuration, sxml_gzip_reader **reader);
void sxml_gzip_reader_destroy(sxml_gzip_reader *reader);
sxml_byte_reader sxml_gzip_reader_as_byte_reader(sxml_gzip_reader *reader);

/* -------------------------------------------------- Auto-detect gzip reader */

typedef struct sxml_auto_gzip_reader sxml_auto_gzip_reader;

typedef struct sxml_auto_gzip_reader_configuration {
    sxml_allocator allocator;
    sxml_byte_reader upstream;
    /* Maximum total output bytes when gzip-compressed; 0 means unbounded. */
    size_t maximum_output_byte_count;
} sxml_auto_gzip_reader_configuration;

SXML_NODISCARD sxml_status sxml_auto_gzip_reader_create(
    const sxml_auto_gzip_reader_configuration *configuration, sxml_auto_gzip_reader **reader);
void sxml_auto_gzip_reader_destroy(sxml_auto_gzip_reader *reader);
sxml_byte_reader sxml_auto_gzip_reader_as_byte_reader(sxml_auto_gzip_reader *reader);
bool sxml_auto_gzip_reader_is_gzip(const sxml_auto_gzip_reader *reader);
