#include "program_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "evaluator_machine_internal.h"
#include "processor_internal.h"

/*
 * Precompiled XQuery query save/load (docs/BYTECODE.md, Task 4).
 * Kept in its own translation unit so linking XPath never pulls in XQuery
 * or XSLT (D227).
 */

sxml_program_view sxml_xquery_query_program(const sxml_xquery_query *query) {
    if (query == NULL) {
        return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_NONE, .internal_unit = NULL};
    }
    return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_XQUERY,
                               .internal_unit = sxml_xquery_query_get_unit(query)};
}

sxml_status sxml_xquery_query_save(const sxml_xquery_query *query,
                                   sxml_output_stream output_stream) {
    if (query == NULL || output_stream.operations == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = sxml_xquery_query_get_processor(query);
    const sxml_ir_unit *unit = sxml_xquery_query_get_unit(query);
    if (processor == NULL || unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_program_encoder encoder;
    sxml_program_encoder_initialize(
        &encoder, &(sxml_program_encoder_configuration){
                      .allocator = processor->allocator,
                      .processor = processor,
                      .symbol_table = sxml_native_symbols_xquery(),
                      .language = SXML_PROGRAM_LANGUAGE_XQUERY});
    sxml_status status = sxml_program_encode_ir_unit(&encoder, unit);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder.body,
                                         (uint8_t)sxml_xquery_query_get_revalidation_mode(query));
    }
    const bool has_serialization = sxml_xquery_query_has_serialization_parameters(query);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder.body, has_serialization ? 1U : 0U);
    }
    if (status == SXML_STATUS_OK && has_serialization) {
        const sxml_serialization_parameters parameters =
            sxml_xquery_query_get_serialization_parameters(query);
        status = sxml_program_encode_serialization_parameters(&encoder, &parameters);
    }
    if (status == SXML_STATUS_OK) {
        const uint16_t flags = (uint16_t)((unit->is_untrusted ? SXML_PROGRAM_FLAG_UNTRUSTED : 0U) |
                                          (unit->reads_source_locations
                                               ? SXML_PROGRAM_FLAG_READS_SOURCE_LOCATIONS
                                               : 0U));
        status = sxml_program_encoder_finish(
            &encoder, &(sxml_program_finish_request){.code_format = SXML_PROGRAM_CODE_FORMAT_BYTECODE,
                                                     .flags = flags,
                                                     .output_stream = output_stream});
    }
    sxml_program_encoder_release(&encoder);
    return status;
}

sxml_status sxml_xquery_query_load(sxml_allocator allocator,
                                   const sxml_program_load_request *request,
                                   sxml_xquery_query **query) {
    if (request == NULL || request->processor == NULL || query == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = request->processor;
    sxml_program_decoder decoder;
    sxml_status status = sxml_program_decoder_start(
        &decoder, &(sxml_program_decoder_configuration){
                      .allocator = processor->allocator,
                      .processor = processor,
                      .symbol_table = sxml_native_symbols_xquery(),
                      .expected_language = SXML_PROGRAM_LANGUAGE_XQUERY,
                      .image_bytes = request->image_bytes});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (decoder.header.code_format != SXML_PROGRAM_CODE_FORMAT_BYTECODE) {
        sxml_program_decoder_release(&decoder);
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    sxml_ir_unit *unit = NULL;
    uint8_t revalidation_byte = 0;
    uint8_t has_serialization_byte = 0;
    sxml_serialization_parameter_reader *parameter_reader = NULL;
    sxml_serialization_parameters serialization_parameters;
    memset(&serialization_parameters, 0, sizeof(serialization_parameters));
    serialization_parameters.serialization_method = SXML_SERIALIZATION_METHOD_XML;

    status = sxml_program_decode_ir_unit(
        &decoder,
        &(sxml_program_ir_decode_options){
            .evaluator_parts = sxml_evaluator_xquery_parts(),
            .get_builtin_schema = sxml_processor_get_builtin_schema,
            .get_function_namespace_schema = sxml_processor_get_function_namespace_schema},
        &unit);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder.reader, &revalidation_byte);
    }
    if (status == SXML_STATUS_OK && revalidation_byte > (uint8_t)SXML_XQUERY_REVALIDATION_SKIP) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder.reader, &has_serialization_byte);
    }
    if (status == SXML_STATUS_OK && has_serialization_byte != 0) {
        status = sxml_serialization_parameter_reader_create(
            processor->allocator,
            &(sxml_serialization_parameter_reader_configuration){
                .allocator = processor->allocator, .item_heap = processor->item_heap},
            &parameter_reader);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_serialization_parameters(&decoder, parameter_reader,
                                                                  &serialization_parameters);
        }
    }
    if (status == SXML_STATUS_OK && decoder.reader.offset != decoder.reader.byte_count) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xquery_query_create_from_unit(
            allocator,
            &(sxml_xquery_loaded_query){
                .processor = processor,
                .unit = unit,
                .parameter_reader = parameter_reader,
                .serialization_parameters = serialization_parameters,
                .revalidation_mode = (sxml_xquery_revalidation_mode)revalidation_byte},
            query);
    }
    if (status != SXML_STATUS_OK) {
        sxml_ir_unit_release(unit);
        sxml_serialization_parameter_reader_destroy(parameter_reader);
    }
    sxml_program_decoder_release(&decoder);
    return status;
}
