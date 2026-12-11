#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sxml/export.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/schematron.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/view.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

/*
 * Precompiled program containers (.sxmlc) (docs/BYTECODE.md).
 *
 * A compiled XPath expression, XQuery query, or XSLT stylesheet can be
 * serialized into a portable binary image (or C byte-array source) and
 * loaded later into any compatible sxml_processor without re-parsing,
 * re-analyzing, or re-lowering the source text.
 *
 * Per-language save and load entry points live in separate translation
 * units so linking XPath never pulls in XQuery or XSLT (D227).
 *
 * Thread safety: follows the processor and program object thread-safety
 * rules (D35). sxml_program_image_has_magic, sxml_program_image_inspect,
 * and sxml_program_image_write_c_source are safe from any thread.
 */

/* The language stored inside a precompiled program container. */
typedef enum sxml_program_language {
    SXML_PROGRAM_LANGUAGE_NONE = 0,
    SXML_PROGRAM_LANGUAGE_XPATH = 1,
    SXML_PROGRAM_LANGUAGE_XQUERY = 2,
    SXML_PROGRAM_LANGUAGE_XSLT = 3,
    SXML_PROGRAM_LANGUAGE_SCHEMATRON = 4,
} sxml_program_language;

/* Borrowed read-only view of a compiled program's bytecode unit. Valid
   while the owning XPath expression, XQuery query, XSLT stylesheet, or
   Schematron schema stays alive. Never destroyed independently. */
typedef struct sxml_program_view {
    sxml_program_language language;
    const void *internal_unit;
} sxml_program_view;

/* The executable representation stored inside a container's code section. */
typedef enum sxml_program_code_format {
    SXML_PROGRAM_CODE_FORMAT_NONE = 0,
    /* Post-pass ANF IR unit. */
    SXML_PROGRAM_CODE_FORMAT_IR = 1,
    /* Linear register bytecode unit. */
    SXML_PROGRAM_CODE_FORMAT_BYTECODE = 2,
} sxml_program_code_format;

/* Summary read from a container's fixed header without loading it. */
typedef struct sxml_program_header_info {
    sxml_program_language language;
    sxml_program_code_format code_format;
    uint16_t format_version;
    uint32_t required_optional_features_mask;
    uint64_t native_table_fingerprint;
    uint64_t features_fingerprint;
    uint32_t payload_byte_count;
} sxml_program_header_info;

/* Request to load a precompiled program container into processor. */
typedef struct sxml_program_load_request {
    /* Processor whose name pool, type registry, item heap, and enabled
       optional features receive the loaded program. Must outlive the
       returned program object. */
    sxml_processor *processor;
    /* Complete .sxmlc container bytes. Borrowed for the call only. */
    sxml_byte_view image_bytes;
    /* Optional diagnostic on failure; may be NULL. */
    sxml_diagnostic *diagnostic;
} sxml_program_load_request;

/* Request to emit a binary container image as a C `static const uint8_t`
   byte-array source snippet. */
typedef struct sxml_program_c_source_request {
    sxml_byte_view image_bytes;
    /* ASCII C identifier (letters, digits, underscores; not starting with
       a digit) used as the generated array and length symbol prefix. */
    sxml_byte_view symbol_name;
} sxml_program_c_source_request;

/* True when image_bytes begins with the 6-byte container magic "SXMLC\0". */
SXML_EXPORT bool sxml_program_image_has_magic(sxml_byte_view image_bytes);

/* Validates the fixed header and checksum of image_bytes and writes its
   metadata to *header_info. Returns SXML_STATUS_MALFORMED_INPUT or
   SXML_STATUS_UNEXPECTED_END_OF_INPUT on invalid or truncated data. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_program_image_inspect(
    sxml_byte_view image_bytes, sxml_program_header_info *header_info);

/* Formats a binary .sxmlc image as a C byte-array definition written to
   output_stream. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_program_image_write_c_source(
    const sxml_program_c_source_request *request, sxml_output_stream output_stream);

/* ----------------------------------------------------------- XPath */

/* Borrowed program view of expression (valid while expression lives). */
SXML_EXPORT sxml_program_view sxml_xpath_expression_program(
    const sxml_xpath_expression *expression);

/* Serializes a compiled XPath expression into a .sxmlc container written to
   output_stream. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_xpath_expression_save(
    const sxml_xpath_expression *expression, sxml_output_stream output_stream);

/* Loads a precompiled XPath expression from a .sxmlc container into
   request->processor. Destroy the returned expression with
   sxml_xpath_expression_destroy. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_xpath_expression_load(
    sxml_allocator allocator, const sxml_program_load_request *request,
    sxml_xpath_expression **expression);

/* ----------------------------------------------------------- XQuery */

/* Borrowed program view of query (valid while query lives). */
SXML_EXPORT sxml_program_view sxml_xquery_query_program(
    const sxml_xquery_query *query);

/* Serializes a compiled XQuery query into a .sxmlc container written to
   output_stream. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_xquery_query_save(
    const sxml_xquery_query *query, sxml_output_stream output_stream);

/* Loads a precompiled XQuery query from a .sxmlc container into
   request->processor. Destroy the returned query with
   sxml_xquery_query_destroy. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_xquery_query_load(
    sxml_allocator allocator, const sxml_program_load_request *request,
    sxml_xquery_query **query);

/* ------------------------------------------------------------ XSLT */

/* Borrowed program view of stylesheet (valid while stylesheet lives). */
SXML_EXPORT sxml_program_view sxml_xslt_stylesheet_program(
    const sxml_xslt_stylesheet *stylesheet);

/* Serializes a compiled XSLT stylesheet into a .sxmlc container written to
   output_stream. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_xslt_stylesheet_save(
    const sxml_xslt_stylesheet *stylesheet, sxml_output_stream output_stream);

/* Loads a precompiled XSLT stylesheet from a .sxmlc container into
   request->processor. Destroy the returned stylesheet with
   sxml_xslt_stylesheet_destroy. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_xslt_stylesheet_load(
    sxml_allocator allocator, const sxml_program_load_request *request,
    sxml_xslt_stylesheet **stylesheet);

/* ------------------------------------------------------ Schematron */

/* Borrowed program view of schematron (valid while schematron lives). */
SXML_EXPORT sxml_program_view sxml_schematron_program(
    const sxml_schematron *schematron);

/* Serializes a compiled Schematron schema into a .sxmlc container written
   to output_stream. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_schematron_save(
    const sxml_schematron *schematron, sxml_output_stream output_stream);

/* Loads a precompiled Schematron schema from a .sxmlc container into
   request->processor. Destroy the returned schema with
   sxml_schematron_destroy. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_schematron_load(
    sxml_allocator allocator, const sxml_program_load_request *request,
    sxml_schematron **schematron);
