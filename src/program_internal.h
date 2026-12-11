#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ir_internal.h"
#include "native_symbols_internal.h"
#include "schematron_internal.h"
#include "sxml/memory.h"
#include "sxml/program.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/xdm.h"
#include "xquery_update_internal.h"
#include "xslt_lower_internal.h"
#include "xslt_whitespace_internal.h"

/*
 * Internal codec for precompiled .sxmlc program containers (docs/BYTECODE.md,
 * Task 4). Internal to sxml.
 *
 * Layout:
 *   [0..39] Fixed 40-byte header (magic "SXMLC\0", version, language,
 *           code_format, flags, required_optional_features_mask,
 *           native_table_fingerprint, features_fingerprint,
 *           payload_byte_count, payload_checksum)
 *   [40..]  Payload:
 *             1. Relocation tables (URIs, prefixes, names, types, native symbols)
 *             2. Constant pool (tagged XDM sequences)
 *             3. Code section (IR unit in format 1; register bytecode in format 2)
 *             4. Language sidecar (XPath / XQuery / XSLT)
 */

enum {
    SXML_PROGRAM_HEADER_BYTE_COUNT = 40U,
    SXML_PROGRAM_FORMAT_VERSION = 1U,
    SXML_PROGRAM_FLAG_UNTRUSTED = 1U << 0U,
    SXML_PROGRAM_FLAG_READS_SOURCE_LOCATIONS = 1U << 1U,
};

/* Growable binary writer backed by sxml_allocator. */
typedef struct sxml_binary_writer {
    sxml_allocator allocator;
    uint8_t *bytes;
    size_t byte_count;
    size_t byte_capacity;
} sxml_binary_writer;

/* Bounds-checked cursor over untrusted input bytes. */
typedef struct sxml_binary_reader {
    const uint8_t *bytes;
    size_t byte_count;
    size_t offset;
} sxml_binary_reader;

void sxml_binary_writer_release(sxml_binary_writer *writer);
SXML_NODISCARD sxml_status sxml_binary_write_bytes(sxml_binary_writer *writer,
                                                   sxml_byte_view view);
SXML_NODISCARD sxml_status sxml_binary_write_uint8(sxml_binary_writer *writer, uint8_t value);
SXML_NODISCARD sxml_status sxml_binary_write_uint16(sxml_binary_writer *writer, uint16_t value);
SXML_NODISCARD sxml_status sxml_binary_write_uint32(sxml_binary_writer *writer, uint32_t value);
SXML_NODISCARD sxml_status sxml_binary_write_uint64(sxml_binary_writer *writer, uint64_t value);
SXML_NODISCARD sxml_status sxml_binary_write_varuint(sxml_binary_writer *writer, uint64_t value);
SXML_NODISCARD sxml_status sxml_binary_write_varsint(sxml_binary_writer *writer, int64_t value);
SXML_NODISCARD sxml_status sxml_binary_write_view(sxml_binary_writer *writer, sxml_byte_view view);
SXML_NODISCARD sxml_status sxml_binary_write_double(sxml_binary_writer *writer, double value);
SXML_NODISCARD sxml_status sxml_binary_write_float(sxml_binary_writer *writer, float value);

SXML_NODISCARD sxml_status sxml_binary_read_uint8(sxml_binary_reader *reader, uint8_t *value);
SXML_NODISCARD sxml_status sxml_binary_read_uint16(sxml_binary_reader *reader, uint16_t *value);
SXML_NODISCARD sxml_status sxml_binary_read_uint32(sxml_binary_reader *reader, uint32_t *value);
SXML_NODISCARD sxml_status sxml_binary_read_uint64(sxml_binary_reader *reader, uint64_t *value);
SXML_NODISCARD sxml_status sxml_binary_read_varuint(sxml_binary_reader *reader, uint64_t *value);
SXML_NODISCARD sxml_status sxml_binary_read_varsint(sxml_binary_reader *reader, int64_t *value);
SXML_NODISCARD sxml_status sxml_binary_read_view(sxml_binary_reader *reader, sxml_byte_view *view);
SXML_NODISCARD sxml_status sxml_binary_read_double(sxml_binary_reader *reader, double *value);
SXML_NODISCARD sxml_status sxml_binary_read_float(sxml_binary_reader *reader, float *value);

/* ----------------------------------------------------- Relocation encoder */

typedef struct sxml_program_encoder {
    sxml_allocator allocator;
    const sxml_processor *processor;
    const sxml_native_symbol_table *symbol_table;
    sxml_program_language language;
    uint32_t required_optional_features_mask;

    /* Custom namespace URIs (index >= SXML_NAMESPACE_WELL_KNOWN_COUNT). */
    sxml_namespace_uri_identifier *custom_uris;
    size_t custom_uri_count;
    size_t custom_uri_capacity;

    /* Prefixes (index > 0). */
    sxml_namespace_prefix_identifier *prefixes;
    size_t prefix_count;
    size_t prefix_capacity;

    /* Expanded names (index > 0). */
    sxml_name_identifier *names;
    size_t name_count;
    size_t name_capacity;

    /* Custom types (index >= SXML_TYPE_BUILTIN_COUNT) in dependency order. */
    sxml_type_identifier *custom_types;
    size_t custom_type_count;
    size_t custom_type_capacity;

    /* Native symbols referenced by the program. */
    const sxml_native_function **native_functions;
    sxml_native_symbol *native_symbols;
    size_t native_symbol_count;
    size_t native_symbol_capacity;

    /* Temporary body buffer holding sections 2, 3, and 4 before prepending
       section 1 (relocation tables) and the 40-byte header. */
    sxml_binary_writer body;
} sxml_program_encoder;

typedef struct sxml_program_encoder_configuration {
    sxml_allocator allocator;
    const sxml_processor *processor;
    const sxml_native_symbol_table *symbol_table;
    sxml_program_language language;
} sxml_program_encoder_configuration;

void sxml_program_encoder_initialize(sxml_program_encoder *encoder,
                                     const sxml_program_encoder_configuration *configuration);
void sxml_program_encoder_release(sxml_program_encoder *encoder);

SXML_NODISCARD sxml_status sxml_program_encoder_intern_uri(
    sxml_program_encoder *encoder, sxml_namespace_uri_identifier uri, uint32_t *encoded_id);
SXML_NODISCARD sxml_status sxml_program_encoder_intern_prefix(
    sxml_program_encoder *encoder, sxml_namespace_prefix_identifier prefix, uint32_t *encoded_id);
SXML_NODISCARD sxml_status sxml_program_encoder_intern_name(
    sxml_program_encoder *encoder, sxml_name_identifier name, uint32_t *encoded_id);
SXML_NODISCARD sxml_status sxml_program_encoder_intern_type(
    sxml_program_encoder *encoder, sxml_type_identifier type, uint32_t *encoded_id);
SXML_NODISCARD sxml_status sxml_program_encoder_intern_native(
    sxml_program_encoder *encoder, const sxml_native_function *native_function,
    uint32_t *encoded_id);

/* Writes the complete .sxmlc container (40-byte header + relocation tables +
   encoder->body) to output_stream. */
typedef struct sxml_program_finish_request {
    sxml_program_code_format code_format;
    uint16_t flags;
    sxml_output_stream output_stream;
} sxml_program_finish_request;

SXML_NODISCARD sxml_status sxml_program_encoder_finish(
    sxml_program_encoder *encoder, const sxml_program_finish_request *request);

/* ----------------------------------------------------- Relocation decoder */

typedef struct sxml_program_decoder {
    sxml_allocator allocator;
    sxml_processor *processor;
    const sxml_native_symbol_table *symbol_table;
    sxml_program_header_info header;
    uint16_t flags;
    sxml_binary_reader reader;

    sxml_namespace_uri_identifier *custom_uris;
    size_t custom_uri_count;
    sxml_namespace_prefix_identifier *prefixes;
    size_t prefix_count;
    sxml_name_identifier *names;
    size_t name_count;
    sxml_type_identifier *custom_types;
    size_t custom_type_count;
    const sxml_native_function **native_functions;
    size_t native_symbol_count;
} sxml_program_decoder;

typedef struct sxml_program_decoder_configuration {
    sxml_allocator allocator;
    sxml_processor *processor;
    const sxml_native_symbol_table *symbol_table;
    sxml_program_language expected_language;
    sxml_byte_view image_bytes;
} sxml_program_decoder_configuration;

/* Validates header, fingerprints, optional-feature availability, and checksum,
   then decodes Section 1 (all relocation tables). */
SXML_NODISCARD sxml_status sxml_program_decoder_start(
    sxml_program_decoder *decoder, const sxml_program_decoder_configuration *configuration);
void sxml_program_decoder_release(sxml_program_decoder *decoder);

SXML_NODISCARD sxml_status sxml_program_decoder_resolve_uri(
    const sxml_program_decoder *decoder, uint32_t encoded_id,
    sxml_namespace_uri_identifier *uri);
SXML_NODISCARD sxml_status sxml_program_decoder_resolve_prefix(
    const sxml_program_decoder *decoder, uint32_t encoded_id,
    sxml_namespace_prefix_identifier *prefix);
SXML_NODISCARD sxml_status sxml_program_decoder_resolve_name(
    const sxml_program_decoder *decoder, uint32_t encoded_id, sxml_name_identifier *name);
SXML_NODISCARD sxml_status sxml_program_decoder_resolve_type(
    const sxml_program_decoder *decoder, uint32_t encoded_id, sxml_type_identifier *type);
SXML_NODISCARD sxml_status sxml_program_decoder_resolve_native(
    const sxml_program_decoder *decoder, uint32_t encoded_id,
    const sxml_native_function **native_function);

/* ------------------------------------------- Shared value & param codecs */

SXML_NODISCARD sxml_status sxml_program_encode_sequence(sxml_program_encoder *encoder,
                                                        sxml_sequence sequence);
SXML_NODISCARD sxml_status sxml_program_decode_sequence(sxml_program_decoder *decoder,
                                                        sxml_sequence *sequence);

SXML_NODISCARD sxml_status sxml_program_encode_item(sxml_program_encoder *encoder,
                                                    sxml_item item);
SXML_NODISCARD sxml_status sxml_program_decode_item(sxml_program_decoder *decoder,
                                                    sxml_item *item);

SXML_NODISCARD sxml_status sxml_program_encode_serialization_parameters(
    sxml_program_encoder *encoder, const sxml_serialization_parameters *parameters);
SXML_NODISCARD sxml_status sxml_program_decode_serialization_parameters(
    sxml_program_decoder *decoder, sxml_serialization_parameter_reader *reader,
    sxml_serialization_parameters *parameters);

/* --------------------------------------------------------- IR unit codec */

SXML_NODISCARD sxml_status sxml_program_read_uint32_var(sxml_binary_reader *reader,
                                                        uint32_t *value);
SXML_NODISCARD sxml_status sxml_program_encode_source_span(sxml_binary_writer *writer,
                                                           sxml_ir_source_span span);
SXML_NODISCARD sxml_status sxml_program_decode_source_span(sxml_binary_reader *reader,
                                                           sxml_ir_source_span *span);
SXML_NODISCARD sxml_status sxml_program_encode_atom(sxml_binary_writer *writer, sxml_ir_atom atom);
SXML_NODISCARD sxml_status sxml_program_decode_atom(sxml_binary_reader *reader, sxml_ir_atom *atom);
SXML_NODISCARD sxml_status sxml_program_encode_focus(sxml_binary_writer *writer,
                                                     sxml_ir_focus focus);
SXML_NODISCARD sxml_status sxml_program_decode_focus(sxml_binary_reader *reader,
                                                     sxml_ir_focus *focus);
SXML_NODISCARD sxml_status sxml_program_encode_sequence_type(sxml_program_encoder *encoder,
                                                             sxml_sequence_type sequence_type);
SXML_NODISCARD sxml_status sxml_program_decode_sequence_type(sxml_program_decoder *decoder,
                                                             sxml_sequence_type *sequence_type);
SXML_NODISCARD sxml_status sxml_program_encode_function_target(sxml_program_encoder *encoder,
                                                               sxml_ir_function_target target);
SXML_NODISCARD sxml_status sxml_program_decode_function_target(sxml_program_decoder *decoder,
                                                               sxml_ir_function_target *target);

SXML_NODISCARD sxml_status sxml_program_encode_bytecode(sxml_program_encoder *encoder,
                                                        const struct sxml_bytecode_program *program);
SXML_NODISCARD sxml_status sxml_program_decode_bytecode(sxml_program_decoder *decoder,
                                                        sxml_ir_unit *unit,
                                                        struct sxml_bytecode_program **program);

SXML_NODISCARD sxml_status sxml_program_encode_ir_unit(sxml_program_encoder *encoder,
                                                       const sxml_ir_unit *unit);

typedef struct sxml_program_ir_decode_options {
    const struct sxml_evaluator_registered_part_view *evaluator_parts;
    sxml_status (*get_builtin_schema)(sxml_processor *processor, const sxml_schema **schema);
    sxml_status (*get_function_namespace_schema)(sxml_processor *processor,
                                                 const sxml_schema **schema);
} sxml_program_ir_decode_options;

SXML_NODISCARD sxml_status sxml_program_decode_ir_unit(
    sxml_program_decoder *decoder, const sxml_program_ir_decode_options *options,
    sxml_ir_unit **unit);

/* -------------------------------------------- Language internal bindings */

/* XPath (defined in src/xpath.c). */
typedef struct sxml_xpath_loaded_expression {
    sxml_processor *processor;
    /* Sealed unit; ownership is transferred on SXML_STATUS_OK. */
    sxml_ir_unit *unit;
    sxml_byte_view static_base_uri;
} sxml_xpath_loaded_expression;

sxml_processor *sxml_xpath_expression_get_processor(const sxml_xpath_expression *expression);
const sxml_ir_unit *sxml_xpath_expression_get_unit(const sxml_xpath_expression *expression);
sxml_byte_view sxml_xpath_expression_get_static_base_uri(
    const sxml_xpath_expression *expression);
SXML_NODISCARD sxml_status sxml_xpath_expression_create_from_unit(
    sxml_allocator allocator, const sxml_xpath_loaded_expression *loaded,
    sxml_xpath_expression **expression);

/* XQuery (defined in src/xquery.c). */
typedef struct sxml_xquery_loaded_query {
    sxml_processor *processor;
    /* Sealed unit; ownership is transferred on SXML_STATUS_OK. */
    sxml_ir_unit *unit;
    /* Optional parameter reader; ownership transferred on SXML_STATUS_OK. */
    sxml_serialization_parameter_reader *parameter_reader;
    sxml_serialization_parameters serialization_parameters;
    sxml_xquery_revalidation_mode revalidation_mode;
} sxml_xquery_loaded_query;

sxml_processor *sxml_xquery_query_get_processor(const sxml_xquery_query *query);
const sxml_ir_unit *sxml_xquery_query_get_unit(const sxml_xquery_query *query);
sxml_xquery_revalidation_mode sxml_xquery_query_get_revalidation_mode(
    const sxml_xquery_query *query);
bool sxml_xquery_query_has_serialization_parameters(const sxml_xquery_query *query);
SXML_NODISCARD sxml_status sxml_xquery_query_create_from_unit(
    sxml_allocator allocator, const sxml_xquery_loaded_query *loaded,
    sxml_xquery_query **query);

/* XSLT (defined in src/xslt.c and src/xslt_output.c). */
struct sxml_xslt_stylesheet_outputs;

typedef struct sxml_xslt_stylesheet_snapshot {
    sxml_processor *processor;
    const sxml_ir_unit *unit;
    const sxml_xslt_invocation_manifest *manifest;
    const struct sxml_xslt_stylesheet_outputs *outputs;
    const sxml_variable_binding *static_parameters;
    size_t static_parameter_count;
    const sxml_xslt_whitespace_rules *whitespace_rules;
    bool prefers_xml_for_xhtml;
} sxml_xslt_stylesheet_snapshot;

typedef struct sxml_xslt_loaded_stylesheet {
    sxml_processor *processor;
    /* Ownership of unit, manifest, outputs, static_parameters, and
       whitespace_rules transfers on SXML_STATUS_OK. */
    sxml_ir_unit *unit;
    sxml_xslt_invocation_manifest manifest;
    struct sxml_xslt_stylesheet_outputs *outputs;
    sxml_variable_binding *static_parameters;
    size_t static_parameter_count;
    sxml_xslt_whitespace_rules whitespace_rules;
    bool prefers_xml_for_xhtml;
} sxml_xslt_loaded_stylesheet;

void sxml_xslt_stylesheet_get_snapshot(const sxml_xslt_stylesheet *stylesheet,
                                       sxml_xslt_stylesheet_snapshot *snapshot);
SXML_NODISCARD sxml_status sxml_xslt_stylesheet_create_from_loaded(
    sxml_allocator allocator, sxml_xslt_loaded_stylesheet *loaded,
    sxml_xslt_stylesheet **stylesheet);

SXML_NODISCARD sxml_status sxml_xslt_outputs_encode(
    sxml_program_encoder *encoder, const struct sxml_xslt_stylesheet_outputs *outputs);
SXML_NODISCARD sxml_status sxml_xslt_outputs_decode(
    sxml_program_decoder *decoder, struct sxml_xslt_stylesheet_outputs **outputs);

/* Shared XSLT body codec reused by Schematron containers (defined in
   src/program_xslt.c). */
SXML_NODISCARD sxml_status sxml_program_encode_xslt_body(
    sxml_program_encoder *encoder, const sxml_xslt_stylesheet_snapshot *snapshot);
SXML_NODISCARD sxml_status sxml_program_decode_xslt_body(
    sxml_program_decoder *decoder, sxml_xslt_loaded_stylesheet *loaded);
void sxml_program_release_loaded_xslt(sxml_allocator allocator,
                                      sxml_xslt_loaded_stylesheet *loaded);

/* Schematron (defined in src/schematron.c). */
typedef struct sxml_schematron_snapshot {
    sxml_processor *processor;
    const sxml_xslt_stylesheet *stylesheet;
    const sxml_schematron_table *table;
    const sxml_byte_view *document_uris;
    size_t document_count;
    sxml_name_identifier fired_rules_name;
} sxml_schematron_snapshot;

typedef struct sxml_schematron_loaded {
    sxml_processor *processor;
    /* Ownership of stylesheet, table, and document_uris transfers on
       SXML_STATUS_OK. */
    sxml_xslt_stylesheet *stylesheet;
    sxml_schematron_table table;
    sxml_byte_view *document_uris;
    size_t document_count;
    sxml_name_identifier fired_rules_name;
} sxml_schematron_loaded;

void sxml_schematron_get_snapshot(const sxml_schematron *schematron,
                                  sxml_schematron_snapshot *snapshot);
SXML_NODISCARD sxml_status sxml_schematron_create_from_loaded(
    sxml_allocator allocator, sxml_schematron_loaded *loaded,
    sxml_schematron **schematron);
