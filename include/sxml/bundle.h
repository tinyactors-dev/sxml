#pragma once

/*
 * Multi-language SXML application bundles (docs/BUNDLES.md):
 *
 * A bundle is a standard POSIX ustar tar archive (optionally gzip-compressed,
 * auto-detected on read) whose first entry is `fast.xml` (namespace
 * `urn:sxml:fast:1`). It packages precompiled `.sxmlc` programs (XPath 4.0,
 * XQuery 4.0, XSLT 4.0, ISO Schematron) alongside data documents (XML, EXI,
 * JSON, text, binary, schemas) keyed by logical URI, and mounts directly as an
 * `sxml_resource_resolver`.
 *
 * Thread safety: an opened `sxml_bundle` is immutable and safe to read from
 * multiple threads concurrently; `sxml_bundle_resolver` is safe to share
 * across processors when its fallback resolver is thread-safe.
 */
#include <stddef.h>
#include <stdint.h>

#include "sxml/export.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/program.h"
#include "sxml/schematron.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/view.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

#ifdef __cplusplus
extern "C" {
#endif

/* An immutable multi-language SXML application bundle opened from a .fast stream. */
typedef struct sxml_bundle sxml_bundle;
/* An sxml_resource_resolver adapter backed by an opened sxml_bundle. */
typedef struct sxml_bundle_resolver sxml_bundle_resolver;

/* Logical role of an entry in a bundle (matches fast.xml @kind). */
typedef enum sxml_bundle_entry_kind {
    SXML_BUNDLE_ENTRY_KIND_NONE = 0,
    SXML_BUNDLE_ENTRY_KIND_XPATH = 1,
    SXML_BUNDLE_ENTRY_KIND_XQUERY = 2,
    SXML_BUNDLE_ENTRY_KIND_XSLT = 3,
    SXML_BUNDLE_ENTRY_KIND_SCHEMATRON = 4,
    SXML_BUNDLE_ENTRY_KIND_XML = 5,
    SXML_BUNDLE_ENTRY_KIND_JSON = 6,
    SXML_BUNDLE_ENTRY_KIND_TEXT = 7,
    SXML_BUNDLE_ENTRY_KIND_BINARY = 8,
    SXML_BUNDLE_ENTRY_KIND_SCHEMA = 9,
    SXML_BUNDLE_ENTRY_KIND_IXML = 10,
    SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA = 11,
    SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA = 12,
    SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA = 13,
} sxml_bundle_entry_kind;

/* Payload encoding of an entry (matches fast.xml @encoding). */
typedef enum sxml_bundle_entry_encoding {
    SXML_BUNDLE_ENTRY_ENCODING_RAW = 0,
    SXML_BUNDLE_ENTRY_ENCODING_SXMLC = 1,
    SXML_BUNDLE_ENTRY_ENCODING_EXI = 2,
} sxml_bundle_entry_encoding;

/* Outer archive compression when writing a bundle. */
typedef enum sxml_bundle_compression {
    SXML_BUNDLE_COMPRESSION_NONE = 0,
    SXML_BUNDLE_COMPRESSION_GZIP = 1,
} sxml_bundle_compression;

/* Metadata for one bundle entry; views are borrowed from the bundle. */
typedef struct sxml_bundle_entry_info {
    sxml_byte_view path;
    sxml_byte_view uri;
    sxml_byte_view media_type;
    sxml_byte_view phase;
    sxml_bundle_entry_kind kind;
    sxml_bundle_entry_encoding encoding;
    size_t byte_count;
    /* Nonzero when the entry's payload bytes are loaded and readable. */
    uint32_t is_loaded;
} sxml_bundle_entry_info;

/* Top-level metadata read from `fast.xml`. */
typedef struct sxml_bundle_info {
    sxml_byte_view name;
    sxml_byte_view base_uri;
    sxml_byte_view entrypoint_uri;
    sxml_program_language entrypoint_language;
    uint32_t required_optional_features_mask;
    uint32_t format_version;
    size_t entry_count;
    /* Nonzero when the source archive was gzip-compressed. */
    uint32_t is_compressed;
} sxml_bundle_info;

/* Optional filter predicate during streaming open: return nonzero to retain
   the entry's payload bytes, or 0 to discard them as the stream passes. */
typedef struct sxml_bundle_entry_filter {
    void *state;
    uint32_t (*include)(void *state, const sxml_bundle_entry_info *entry);
} sxml_bundle_entry_filter;

/* Input source and options for sxml_bundle_open and sxml_bundle_inspect. */
typedef struct sxml_bundle_open_request {
    sxml_allocator allocator;
    /* Borrowed archive bytes (used when reader.operations == NULL). For an
       uncompressed .tar opened from bytes, entry payloads are zero-copy views
       into bytes, so bytes must outlive the opened bundle. */
    sxml_byte_view bytes;
    /* Optional streaming source (used when reader.operations != NULL). */
    sxml_byte_reader reader;
    /* Maximum total uncompressed bytes accepted; 0 uses a 256 MiB default. */
    size_t maximum_uncompressed_byte_count;
    /* Optional selective-loading predicate (ignored by sxml_bundle_inspect). */
    sxml_bundle_entry_filter filter;
} sxml_bundle_open_request;

/*
 * Reads ONLY `fast.xml` (the first entry of the tar / tar.gz stream)
 * and stops immediately without inflating or consuming the rest of the archive.
 * All entries in the returned bundle have `is_loaded == 0`.
 */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_inspect(
    const sxml_bundle_open_request *request, sxml_bundle **bundle);

/*
 * Opens a `.tar` or `.tar.gz` bundle (auto-detected), parses `fast.xml`,
 * and loads every entry accepted by request->filter (all entries when NULL).
 */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_open(
    const sxml_bundle_open_request *request, sxml_bundle **bundle);

/* Releases an opened sxml_bundle and all owned payload buffers. */
SXML_EXPORT void sxml_bundle_destroy(sxml_bundle *bundle);

/* Writes the bundle's top-level fast.xml metadata into *info (views borrowed from bundle). */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_get_info(
    const sxml_bundle *bundle, sxml_bundle_info *info);

/* Returns the number of entries declared in fast.xml. */
SXML_EXPORT size_t sxml_bundle_entry_count(const sxml_bundle *bundle);

/* Writes metadata for entry_index into *entry (views borrowed from bundle). */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_get_entry(
    const sxml_bundle *bundle, size_t entry_index, sxml_bundle_entry_info *entry);

/* Looks up an entry by its logical URI in O(log N). Returns SXML_STATUS_OK
   when found, or SXML_STATUS_INDEX_OUT_OF_RANGE when absent. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_find_uri(
    const sxml_bundle *bundle, sxml_byte_view uri, size_t *entry_index);

/* Returns the loaded payload bytes of entry_index (borrowed from bundle).
   Returns SXML_STATUS_INVALID_ARGUMENT if the entry was not loaded. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_read_entry(
    const sxml_bundle *bundle, size_t entry_index, sxml_byte_view *bytes);

/* ----------------------------------------------------- Resolver adapter */

/* Configuration for creating an sxml_bundle_resolver over an opened bundle. */
typedef struct sxml_bundle_resolver_configuration {
    sxml_allocator allocator;
    /* Borrowed: must outlive the bundle resolver. */
    const sxml_bundle *bundle;
    /* Optional fallback resolver invoked when a URI is not in bundle. */
    sxml_resource_resolver fallback;
} sxml_bundle_resolver_configuration;

/* Creates a resource resolver backed by configuration->bundle (with optional fallback). */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_resolver_create(
    const sxml_bundle_resolver_configuration *configuration,
    sxml_bundle_resolver **resolver);

/* Destroys an sxml_bundle_resolver created by sxml_bundle_resolver_create. */
SXML_EXPORT void sxml_bundle_resolver_destroy(sxml_bundle_resolver *resolver);

/* Returns an sxml_resource_resolver view bound to resolver for processor configuration. */
SXML_EXPORT sxml_resource_resolver sxml_bundle_resolver_as_resource_resolver(
    sxml_bundle_resolver *resolver);

/* --------------------------------------------------------------- Programs */

/*
 * An entry of a bundle made runnable: the program of language, loaded
 * from its .sxmlc image or compiled from its source. Exactly one of
 * expression, query, stylesheet and schematron is set, the one of
 * language; the caller evaluates it as that language's header says and
 * gives it back to sxml_bundle_program_destroy.
 */
typedef struct sxml_bundle_program {
    sxml_program_language language;
    sxml_xpath_expression *expression;
    sxml_xquery_query *query;
    sxml_xslt_stylesheet *stylesheet;
    sxml_schematron *schematron;
} sxml_bundle_program;

/* Which entry of which bundle to make runnable, and for which processor.
   Borrowed for the call. */
typedef struct sxml_bundle_program_request {
    sxml_processor *processor;
    const sxml_bundle *bundle;
    /* The entry's logical URI; empty for the bundle's entrypoint. */
    sxml_byte_view entry_uri;
    /* The language to run the entry as; SXML_PROGRAM_LANGUAGE_NONE for the
       bundle's entrypoint language when entry_uri is empty and the bundle
       names one, else the language of the entry's kind. */
    sxml_program_language language;
    /* Receives a static error of compiling a source entry; may be NULL. */
    sxml_error_record *error_record;
    /* External variables for XPath source only. Images already declare theirs. */
    sxml_variable_declaration_view variable_declarations;
} sxml_bundle_program_request;

/*
 * Makes the program of request's entry and writes it to *program, its
 * objects from allocator. Imports, includes and documents the program
 * reads resolve through the processor's resource resolver: a caller that
 * wants them from the bundle configures the processor with a
 * sxml_bundle_resolver over it.
 *
 * Returns SXML_STATUS_INDEX_OUT_OF_RANGE when no entry has the URI;
 * SXML_STATUS_INVALID_ARGUMENT when entry_uri is empty and the bundle has
 * no entrypoint, when the entry is not loaded, or when it is not a
 * program (data, a schema); and the failures of loading or compiling the
 * program. *program is zeroed on failure.
 */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_program_create(
    sxml_allocator allocator, const sxml_bundle_program_request *request,
    sxml_bundle_program *program);

/* Destroys the program sxml_bundle_program_create made and zeroes it;
   a zeroed program does nothing. */
SXML_EXPORT void sxml_bundle_program_destroy(sxml_bundle_program *program);

/* ------------------------------------------------------- Streaming writer */

/* One entry to write into a .fast bundle via sxml_bundle_write. */
typedef struct sxml_bundle_write_entry {
    sxml_byte_view path;
    sxml_byte_view uri;
    sxml_byte_view media_type;
    sxml_byte_view phase;
    sxml_bundle_entry_kind kind;
    sxml_bundle_entry_encoding encoding;
    sxml_byte_view content;
} sxml_bundle_write_entry;

/* Parameters and entry list for streaming a .fast bundle with sxml_bundle_write. */
typedef struct sxml_bundle_write_request {
    sxml_allocator allocator;
    sxml_output_stream output_stream;
    sxml_bundle_compression compression;
    sxml_byte_view name;
    sxml_byte_view base_uri;
    sxml_byte_view entrypoint_uri;
    sxml_program_language entrypoint_language;
    const sxml_byte_view *required_features;
    size_t required_feature_count;
    const sxml_bundle_write_entry *entries;
    size_t entry_count;
} sxml_bundle_write_request;

/*
 * Streams `fast.xml` followed by each entry directly into
 * request->output_stream as POSIX ustar tar (optionally gzip-compressed).
 */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_bundle_write(
    const sxml_bundle_write_request *request);

#ifdef __cplusplus
}
#endif
