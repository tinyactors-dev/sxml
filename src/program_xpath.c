#include "program_internal.h"

#include <stddef.h>
#include <stdint.h>

#include "evaluator_machine_internal.h"
#include "processor_internal.h"

/*
 * Precompiled XPath expression save/load (docs/BYTECODE.md, Task 4).
 * Kept in its own translation unit so linking XPath never pulls in XQuery
 * or XSLT (D227).
 */

sxml_program_view sxml_xpath_expression_program(const sxml_xpath_expression *expression) {
    if (expression == NULL) {
        return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_NONE, .internal_unit = NULL};
    }
    return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_XPATH,
                               .internal_unit = sxml_xpath_expression_get_unit(expression)};
}

sxml_status sxml_xpath_expression_save(const sxml_xpath_expression *expression,
                                       sxml_output_stream output_stream) {
    if (expression == NULL || output_stream.operations == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = sxml_xpath_expression_get_processor(expression);
    const sxml_ir_unit *unit = sxml_xpath_expression_get_unit(expression);
    if (processor == NULL || unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_program_encoder encoder;
    sxml_program_encoder_initialize(
        &encoder, &(sxml_program_encoder_configuration){
                      .allocator = processor->allocator,
                      .processor = processor,
                      .symbol_table = sxml_native_symbols_xpath(),
                      .language = SXML_PROGRAM_LANGUAGE_XPATH});
    sxml_status status = sxml_program_encode_ir_unit(&encoder, unit);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_view(&encoder.body,
                                        sxml_xpath_expression_get_static_base_uri(expression));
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

sxml_status sxml_xpath_expression_load(sxml_allocator allocator,
                                       const sxml_program_load_request *request,
                                       sxml_xpath_expression **expression) {
    if (request == NULL || request->processor == NULL || expression == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = request->processor;
    sxml_program_decoder decoder;
    sxml_status status = sxml_program_decoder_start(
        &decoder, &(sxml_program_decoder_configuration){
                      .allocator = processor->allocator,
                      .processor = processor,
                      .symbol_table = sxml_native_symbols_xpath(),
                      .expected_language = SXML_PROGRAM_LANGUAGE_XPATH,
                      .image_bytes = request->image_bytes});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (decoder.header.code_format != SXML_PROGRAM_CODE_FORMAT_BYTECODE) {
        sxml_program_decoder_release(&decoder);
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    sxml_ir_unit *unit = NULL;
    sxml_byte_view static_base_uri = {.bytes = NULL, .byte_count = 0};
    status = sxml_program_decode_ir_unit(
        &decoder,
        &(sxml_program_ir_decode_options){.evaluator_parts = sxml_evaluator_xpath_parts()}, &unit);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_view(&decoder.reader, &static_base_uri);
    }
    if (status == SXML_STATUS_OK && decoder.reader.offset != decoder.reader.byte_count) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xpath_expression_create_from_unit(
            allocator,
            &(sxml_xpath_loaded_expression){.processor = processor,
                                            .unit = unit,
                                            .static_base_uri = static_base_uri},
            expression);
    }
    if (status != SXML_STATUS_OK) {
        sxml_ir_unit_release(unit);
    }
    sxml_program_decoder_release(&decoder);
    return status;
}
