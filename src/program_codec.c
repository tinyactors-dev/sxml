#include "program_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "function_library_internal.h"
#include "processor_internal.h"
#include "serialize_internal.h"
#include "sxml/exi.h"
#include "sxml/name.h"
#include "sxml/string.h"
#include "sxml/types.h"
#include "types_internal.h"
#include "xdm_internal.h"

/*
 * Binary container codec (docs/BYTECODE.md, Task 4): wire primitives,
 * 40-byte header + checksum, C byte-array formatter, relocation tables
 * (URIs, prefixes, names, 3-phase types, native symbols), iterative XDM
 * constant sequence codec, and serialization parameters codec.
 */

static const uint8_t sxml_program_magic[6] = {'S', 'X', 'M', 'L', 'C', '\0'};

static const uint32_t sxml_fnv32_offset_basis = UINT32_C(2166136261);
static const uint32_t sxml_fnv32_prime = UINT32_C(16777619);

enum {
    SXML_PROGRAM_MAX_NESTING_DEPTH = 1024U,
    SXML_PROGRAM_MAX_TABLE_ENTRIES = 1000000U,
};

static uint32_t compute_checksum(sxml_byte_view bytes) {
    uint32_t state = sxml_fnv32_offset_basis;
    for (size_t byte_index = 0; byte_index < bytes.byte_count; byte_index += 1) {
        state = (state ^ (uint32_t)bytes.bytes[byte_index]) * sxml_fnv32_prime;
    }
    return state;
}

/* ----------------------------------------------------- Binary writer */

void sxml_binary_writer_release(sxml_binary_writer *writer) {
    if (writer == NULL) {
        return;
    }
    sxml_allocator_release(writer->allocator, writer->bytes);
    writer->bytes = NULL;
    writer->byte_count = 0;
    writer->byte_capacity = 0;
}

static sxml_status writer_reserve(sxml_binary_writer *writer, size_t extra_bytes) {
    size_t needed = 0;
    sxml_status status = sxml_size_add(writer->byte_count, extra_bytes, &needed);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (needed <= writer->byte_capacity) {
        return SXML_STATUS_OK;
    }
    size_t capacity = writer->byte_capacity == 0 ? 256U : writer->byte_capacity;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2U) {
            capacity = needed;
            break;
        }
        capacity *= 2U;
    }
    void *memory = NULL;
    status = sxml_allocator_allocate(
        writer->allocator,
        (sxml_allocation_request){.byte_count = capacity, .alignment = alignof(uint8_t)}, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (writer->byte_count > 0) {
        memcpy(memory, writer->bytes, writer->byte_count);
    }
    sxml_allocator_release(writer->allocator, writer->bytes);
    writer->bytes = (uint8_t *)memory;
    writer->byte_capacity = capacity;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_write_bytes(sxml_binary_writer *writer, sxml_byte_view view) {
    if (view.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    if (view.bytes == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_status status = writer_reserve(writer, view.byte_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memcpy(writer->bytes + writer->byte_count, view.bytes, view.byte_count);
    writer->byte_count += view.byte_count;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_write_uint8(sxml_binary_writer *writer, uint8_t value) {
    const sxml_status status = writer_reserve(writer, 1U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    writer->bytes[writer->byte_count] = value;
    writer->byte_count += 1U;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_write_uint16(sxml_binary_writer *writer, uint16_t value) {
    const uint8_t octets[2] = {(uint8_t)(value & 0xffU), (uint8_t)((value >> 8U) & 0xffU)};
    return sxml_binary_write_bytes(writer, (sxml_byte_view){.bytes = octets, .byte_count = 2U});
}

sxml_status sxml_binary_write_uint32(sxml_binary_writer *writer, uint32_t value) {
    const uint8_t octets[4] = {(uint8_t)(value & 0xffU), (uint8_t)((value >> 8U) & 0xffU),
                               (uint8_t)((value >> 16U) & 0xffU),
                               (uint8_t)((value >> 24U) & 0xffU)};
    return sxml_binary_write_bytes(writer, (sxml_byte_view){.bytes = octets, .byte_count = 4U});
}

sxml_status sxml_binary_write_uint64(sxml_binary_writer *writer, uint64_t value) {
    uint8_t octets[8];
    for (size_t octet_index = 0; octet_index < 8U; octet_index += 1U) {
        octets[octet_index] = (uint8_t)((value >> (octet_index * 8U)) & 0xffU);
    }
    return sxml_binary_write_bytes(writer, (sxml_byte_view){.bytes = octets, .byte_count = 8U});
}

sxml_status sxml_binary_write_varuint(sxml_binary_writer *writer, uint64_t value) {
    uint8_t octets[10];
    size_t count = 0;
    do {
        uint8_t byte = (uint8_t)(value & 0x7fU);
        value >>= 7U;
        if (value != 0) {
            byte |= 0x80U;
        }
        octets[count] = byte;
        count += 1U;
    } while (value != 0);
    return sxml_binary_write_bytes(writer, (sxml_byte_view){.bytes = octets, .byte_count = count});
}

sxml_status sxml_binary_write_varsint(sxml_binary_writer *writer, int64_t value) {
    const uint64_t raw = (uint64_t)value;
    const uint64_t zigzag = (raw << 1U) ^ (uint64_t)(value < 0 ? UINT64_MAX : 0U);
    return sxml_binary_write_varuint(writer, zigzag);
}

sxml_status sxml_binary_write_view(sxml_binary_writer *writer, sxml_byte_view view) {
    const sxml_status status = sxml_binary_write_varuint(writer, (uint64_t)view.byte_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_binary_write_bytes(writer, view);
}

sxml_status sxml_binary_write_double(sxml_binary_writer *writer, double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return sxml_binary_write_uint64(writer, bits);
}

sxml_status sxml_binary_write_float(sxml_binary_writer *writer, float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return sxml_binary_write_uint32(writer, bits);
}

/* ----------------------------------------------------- Binary reader */

static sxml_status reader_require(const sxml_binary_reader *reader, size_t needed) {
    if (needed > reader->byte_count - reader->offset) {
        return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
    }
    return SXML_STATUS_OK;
}

// ast-grep-ignore: pointer-parameter-without-length
sxml_status sxml_binary_read_uint8(sxml_binary_reader *reader, uint8_t *value) {
    const sxml_status status = reader_require(reader, 1U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *value = reader->bytes[reader->offset];
    reader->offset += 1U;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_read_uint16(sxml_binary_reader *reader, uint16_t *value) {
    const sxml_status status = reader_require(reader, 2U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint8_t *cursor = reader->bytes + reader->offset;
    *value = (uint16_t)((uint16_t)cursor[0] | ((uint16_t)cursor[1] << 8U));
    reader->offset += 2U;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_read_uint32(sxml_binary_reader *reader, uint32_t *value) {
    const sxml_status status = reader_require(reader, 4U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint8_t *cursor = reader->bytes + reader->offset;
    *value = (uint32_t)cursor[0] | ((uint32_t)cursor[1] << 8U) | ((uint32_t)cursor[2] << 16U) |
             ((uint32_t)cursor[3] << 24U);
    reader->offset += 4U;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_read_uint64(sxml_binary_reader *reader, uint64_t *value) {
    const sxml_status status = reader_require(reader, 8U);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint8_t *cursor = reader->bytes + reader->offset;
    uint64_t result = 0;
    for (size_t octet_index = 0; octet_index < 8U; octet_index += 1U) {
        result |= (uint64_t)cursor[octet_index] << (octet_index * 8U);
    }
    *value = result;
    reader->offset += 8U;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_read_varuint(sxml_binary_reader *reader, uint64_t *value) {
    uint64_t result = 0;
    unsigned shift = 0;
    for (unsigned byte_number = 0; byte_number < 10U; byte_number += 1U) {
        uint8_t byte = 0;
        const sxml_status status = sxml_binary_read_uint8(reader, &byte);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (byte_number == 9U && byte > 1U) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        result |= (uint64_t)(byte & 0x7fU) << shift;
        if ((byte & 0x80U) == 0) {
            *value = result;
            return SXML_STATUS_OK;
        }
        shift += 7U;
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

sxml_status sxml_binary_read_varsint(sxml_binary_reader *reader, int64_t *value) {
    uint64_t zigzag = 0;
    const sxml_status status = sxml_binary_read_varuint(reader, &zigzag);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint64_t raw = (zigzag >> 1U) ^ (uint64_t)(-(int64_t)(zigzag & 1U));
    *value = (int64_t)raw;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_read_view(sxml_binary_reader *reader, sxml_byte_view *view) {
    uint64_t length = 0;
    sxml_status status = sxml_binary_read_varuint(reader, &length);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (length > SIZE_MAX) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    status = reader_require(reader, (size_t)length);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *view = (sxml_byte_view){.bytes = length == 0 ? NULL : reader->bytes + reader->offset,
                             .byte_count = (size_t)length};
    reader->offset += (size_t)length;
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_read_double(sxml_binary_reader *reader, double *value) {
    uint64_t bits = 0;
    const sxml_status status = sxml_binary_read_uint64(reader, &bits);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memcpy(value, &bits, sizeof(*value));
    return SXML_STATUS_OK;
}

sxml_status sxml_binary_read_float(sxml_binary_reader *reader, float *value) {
    uint32_t bits = 0;
    const sxml_status status = sxml_binary_read_uint32(reader, &bits);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memcpy(value, &bits, sizeof(*value));
    return SXML_STATUS_OK;
}

static sxml_status read_uint32_var(sxml_binary_reader *reader, uint32_t *value) {
    uint64_t wide = 0;
    const sxml_status status = sxml_binary_read_varuint(reader, &wide);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (wide > UINT32_MAX) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *value = (uint32_t)wide;
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Public header API */

bool sxml_program_image_has_magic(sxml_byte_view image_bytes) {
    if (image_bytes.bytes == NULL || image_bytes.byte_count < sizeof(sxml_program_magic)) {
        return false;
    }
    return memcmp(image_bytes.bytes, sxml_program_magic, sizeof(sxml_program_magic)) == 0;
}

static sxml_status parse_header(sxml_byte_view image_bytes, sxml_program_header_info *header_info,
                                uint16_t *flags_out) {
    if (image_bytes.bytes == NULL && image_bytes.byte_count > 0) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (image_bytes.byte_count < SXML_PROGRAM_HEADER_BYTE_COUNT) {
        return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
    }
    if (!sxml_program_image_has_magic(image_bytes)) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    sxml_binary_reader reader = {.bytes = image_bytes.bytes,
                                 .byte_count = image_bytes.byte_count,
                                 .offset = sizeof(sxml_program_magic)};
    uint16_t format_version = 0;
    uint8_t language_byte = 0;
    uint8_t code_format_byte = 0;
    uint16_t flags = 0;
    uint32_t feature_mask = 0;
    uint64_t native_fingerprint = 0;
    uint64_t features_fingerprint = 0;
    uint32_t payload_byte_count = 0;
    uint32_t payload_checksum = 0;
    sxml_status status = sxml_binary_read_uint16(&reader, &format_version);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&reader, &language_byte);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&reader, &code_format_byte);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint16(&reader, &flags);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint32(&reader, &feature_mask);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint64(&reader, &native_fingerprint);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint64(&reader, &features_fingerprint);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint32(&reader, &payload_byte_count);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint32(&reader, &payload_checksum);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (format_version != SXML_PROGRAM_FORMAT_VERSION) {
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    if (language_byte < (uint8_t)SXML_PROGRAM_LANGUAGE_XPATH ||
        language_byte > (uint8_t)SXML_PROGRAM_LANGUAGE_SCHEMATRON) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (code_format_byte != (uint8_t)SXML_PROGRAM_CODE_FORMAT_IR &&
        code_format_byte != (uint8_t)SXML_PROGRAM_CODE_FORMAT_BYTECODE) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (image_bytes.byte_count - SXML_PROGRAM_HEADER_BYTE_COUNT != (size_t)payload_byte_count) {
        return image_bytes.byte_count - SXML_PROGRAM_HEADER_BYTE_COUNT < (size_t)payload_byte_count
                   ? SXML_STATUS_UNEXPECTED_END_OF_INPUT
                   : SXML_STATUS_MALFORMED_INPUT;
    }
    const sxml_byte_view payload = {.bytes = image_bytes.bytes + SXML_PROGRAM_HEADER_BYTE_COUNT,
                                    .byte_count = (size_t)payload_byte_count};
    if (compute_checksum(payload) != payload_checksum) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (header_info != NULL) {
        *header_info = (sxml_program_header_info){
            .language = (sxml_program_language)language_byte,
            .code_format = (sxml_program_code_format)code_format_byte,
            .format_version = format_version,
            .required_optional_features_mask = feature_mask,
            .native_table_fingerprint = native_fingerprint,
            .features_fingerprint = features_fingerprint,
            .payload_byte_count = payload_byte_count};
    }
    if (flags_out != NULL) {
        *flags_out = flags;
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_program_image_inspect(sxml_byte_view image_bytes,
                                       sxml_program_header_info *header_info) {
    if (header_info == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return parse_header(image_bytes, header_info, NULL);
}

static bool is_valid_c_identifier(sxml_byte_view identifier) {
    if (identifier.bytes == NULL || identifier.byte_count == 0) {
        return false;
    }
    for (size_t byte_index = 0; byte_index < identifier.byte_count; byte_index += 1U) {
        const uint8_t byte = identifier.bytes[byte_index];
        const bool is_letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
                               byte == '_';
        const bool is_digit = byte >= '0' && byte <= '9';
        if (byte_index == 0 ? !is_letter : (!is_letter && !is_digit)) {
            return false;
        }
    }
    return true;
}

static sxml_status stream_write_view(sxml_output_stream stream, sxml_byte_view text) {
    return stream.operations->write(stream.state, text);
}

sxml_status sxml_program_image_write_c_source(const sxml_program_c_source_request *request,
                                              sxml_output_stream output_stream) {
    if (request == NULL || output_stream.operations == NULL ||
        output_stream.operations->write == NULL || !is_valid_c_identifier(request->symbol_name) ||
        (request->image_bytes.byte_count > 0 && request->image_bytes.bytes == NULL)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    static const char hex_digits[] = "0123456789abcdef";
    sxml_status status = stream_write_view(
        output_stream, SXML_BYTE_VIEW_FROM_LITERAL(
                           "/* Generated by sxml compile. */\n#include <stddef.h>\n#include "
                           "<stdint.h>\n\nstatic const uint8_t "));
    if (status == SXML_STATUS_OK) {
        status = output_stream.operations->write(output_stream.state, request->symbol_name);
    }
    if (status == SXML_STATUS_OK) {
        status = stream_write_view(output_stream, SXML_BYTE_VIEW_FROM_LITERAL("[] = {\n"));
    }
    for (size_t byte_index = 0;
         status == SXML_STATUS_OK && byte_index < request->image_bytes.byte_count;
         byte_index += 1U) {
        if ((byte_index % 12U) == 0) {
            status = stream_write_view(output_stream, SXML_BYTE_VIEW_FROM_LITERAL("    "));
        }
        if (status == SXML_STATUS_OK) {
            const uint8_t byte = request->image_bytes.bytes[byte_index];
            uint8_t formatted[6] = {'0', 'x', (uint8_t)hex_digits[(byte >> 4U) & 0x0fU],
                                    (uint8_t)hex_digits[byte & 0x0fU], ',', ' '};
            const bool is_line_end = ((byte_index + 1U) % 12U) == 0 ||
                                     byte_index + 1U == request->image_bytes.byte_count;
            if (is_line_end) {
                formatted[5] = '\n';
            }
            status = output_stream.operations->write(
                output_stream.state, (sxml_byte_view){.bytes = formatted, .byte_count = 6U});
        }
    }
    if (status == SXML_STATUS_OK && request->image_bytes.byte_count == 0) {
        status = stream_write_view(output_stream, SXML_BYTE_VIEW_FROM_LITERAL("    0x00,\n"));
    }
    if (status == SXML_STATUS_OK) {
        status = stream_write_view(output_stream,
                                   SXML_BYTE_VIEW_FROM_LITERAL("};\nstatic const size_t "));
    }
    if (status == SXML_STATUS_OK) {
        status = output_stream.operations->write(output_stream.state, request->symbol_name);
    }
    if (status == SXML_STATUS_OK) {
        char length_buffer[64];
        size_t value = request->image_bytes.byte_count;
        char digits[32];
        size_t digit_count = 0;
        do {
            digits[digit_count] = (char)('0' + (value % 10U));
            digit_count += 1U;
            value /= 10U;
        } while (value != 0);
        const char prefix[] = "_byte_count = ";
        size_t position = sizeof(prefix) - 1U;
        memcpy(length_buffer, prefix, position);
        for (size_t digit_index = 0; digit_index < digit_count; digit_index += 1U) {
            length_buffer[position] = digits[digit_count - 1U - digit_index];
            position += 1U;
        }
        length_buffer[position] = 'U';
        length_buffer[position + 1U] = ';';
        length_buffer[position + 2U] = '\n';
        position += 3U;
        status = output_stream.operations->write(
            output_stream.state,
            (sxml_byte_view){.bytes = (const uint8_t *)length_buffer, .byte_count = position});
    }
    return status;
}

/* ------------------------------------------------- Relocation encoder */

typedef struct sxml_array_grow_request {
    void **elements;
    size_t element_count;
    size_t *element_capacity;
    size_t element_size;
    size_t element_alignment;
} sxml_array_grow_request;

static sxml_status grow_array(sxml_allocator allocator, const sxml_array_grow_request *request) {
    if (request->element_count < *request->element_capacity) {
        return SXML_STATUS_OK;
    }
    const size_t new_capacity =
        *request->element_capacity == 0 ? 16U : *request->element_capacity * 2U;
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(new_capacity, request->element_size, &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = request->element_alignment},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (request->element_count > 0) {
        memcpy(memory, *request->elements, request->element_count * request->element_size);
    }
    sxml_allocator_release(allocator, *request->elements);
    *request->elements = memory;
    *request->element_capacity = new_capacity;
    return SXML_STATUS_OK;
}

void sxml_program_encoder_initialize(sxml_program_encoder *encoder,
                                     const sxml_program_encoder_configuration *configuration) {
    memset(encoder, 0, sizeof(*encoder));
    encoder->allocator = configuration->allocator;
    encoder->processor = configuration->processor;
    encoder->symbol_table = configuration->symbol_table;
    encoder->language = configuration->language;
    encoder->body.allocator = configuration->allocator;
}

void sxml_program_encoder_release(sxml_program_encoder *encoder) {
    if (encoder == NULL) {
        return;
    }
    sxml_allocator_release(encoder->allocator, encoder->custom_uris);
    sxml_allocator_release(encoder->allocator, encoder->prefixes);
    sxml_allocator_release(encoder->allocator, encoder->names);
    sxml_allocator_release(encoder->allocator, encoder->custom_types);
    sxml_allocator_release(encoder->allocator, (void *)encoder->native_functions);
    sxml_allocator_release(encoder->allocator, encoder->native_symbols);
    sxml_binary_writer_release(&encoder->body);
    memset(encoder, 0, sizeof(*encoder));
}

sxml_status sxml_program_encoder_intern_uri(sxml_program_encoder *encoder,
                                            sxml_namespace_uri_identifier uri,
                                            uint32_t *encoded_id) {
    if (uri.index < SXML_NAMESPACE_WELL_KNOWN_COUNT) {
        *encoded_id = uri.index;
        return SXML_STATUS_OK;
    }
    for (size_t uri_index = 0; uri_index < encoder->custom_uri_count; uri_index += 1U) {
        if (encoder->custom_uris[uri_index].index == uri.index) {
            *encoded_id = SXML_NAMESPACE_WELL_KNOWN_COUNT + (uint32_t)uri_index;
            return SXML_STATUS_OK;
        }
    }
    void *storage = encoder->custom_uris;
    const sxml_status status = grow_array(
        encoder->allocator,
        &(sxml_array_grow_request){.elements = &storage,
                                   .element_count = encoder->custom_uri_count,
                                   .element_capacity = &encoder->custom_uri_capacity,
                                   .element_size = sizeof(sxml_namespace_uri_identifier),
                                   .element_alignment = alignof(sxml_namespace_uri_identifier)});
    encoder->custom_uris = (sxml_namespace_uri_identifier *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    encoder->custom_uris[encoder->custom_uri_count] = uri;
    *encoded_id = SXML_NAMESPACE_WELL_KNOWN_COUNT + (uint32_t)encoder->custom_uri_count;
    encoder->custom_uri_count += 1U;
    return SXML_STATUS_OK;
}

sxml_status sxml_program_encoder_intern_prefix(sxml_program_encoder *encoder,
                                               sxml_namespace_prefix_identifier prefix,
                                               uint32_t *encoded_id) {
    if (prefix.index == 0) {
        *encoded_id = 0;
        return SXML_STATUS_OK;
    }
    for (size_t prefix_index = 0; prefix_index < encoder->prefix_count; prefix_index += 1U) {
        if (encoder->prefixes[prefix_index].index == prefix.index) {
            *encoded_id = (uint32_t)prefix_index + 1U;
            return SXML_STATUS_OK;
        }
    }
    void *storage = encoder->prefixes;
    const sxml_status status = grow_array(
        encoder->allocator,
        &(sxml_array_grow_request){.elements = &storage,
                                   .element_count = encoder->prefix_count,
                                   .element_capacity = &encoder->prefix_capacity,
                                   .element_size = sizeof(sxml_namespace_prefix_identifier),
                                   .element_alignment = alignof(sxml_namespace_prefix_identifier)});
    encoder->prefixes = (sxml_namespace_prefix_identifier *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    encoder->prefixes[encoder->prefix_count] = prefix;
    encoder->prefix_count += 1U;
    *encoded_id = (uint32_t)encoder->prefix_count;
    return SXML_STATUS_OK;
}

sxml_status sxml_program_encoder_intern_name(sxml_program_encoder *encoder,
                                             sxml_name_identifier name, uint32_t *encoded_id) {
    if (name.index == 0) {
        *encoded_id = 0;
        return SXML_STATUS_OK;
    }
    for (size_t name_index = 0; name_index < encoder->name_count; name_index += 1U) {
        if (encoder->names[name_index].index == name.index) {
            *encoded_id = (uint32_t)name_index + 1U;
            return SXML_STATUS_OK;
        }
    }
    sxml_name_parts parts;
    sxml_status status = sxml_name_pool_get_name_parts(encoder->processor->name_pool, name, &parts);
    uint32_t uri_id = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_program_encoder_intern_uri(encoder, parts.namespace_uri, &uri_id);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *storage = encoder->names;
    status = grow_array(
        encoder->allocator,
        &(sxml_array_grow_request){.elements = &storage,
                                   .element_count = encoder->name_count,
                                   .element_capacity = &encoder->name_capacity,
                                   .element_size = sizeof(sxml_name_identifier),
                                   .element_alignment = alignof(sxml_name_identifier)});
    encoder->names = (sxml_name_identifier *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    encoder->names[encoder->name_count] = name;
    encoder->name_count += 1U;
    *encoded_id = (uint32_t)encoder->name_count;
    return SXML_STATUS_OK;
}

static bool find_custom_type(const sxml_program_encoder *encoder, sxml_type_identifier type,
                             uint32_t *encoded_id) {
    for (size_t type_index = 0; type_index < encoder->custom_type_count; type_index += 1U) {
        if (encoder->custom_types[type_index].index == type.index) {
            *encoded_id = SXML_TYPE_BUILTIN_COUNT + (uint32_t)type_index;
            return true;
        }
    }
    return false;
}

static sxml_status append_custom_type(sxml_program_encoder *encoder, sxml_type_identifier type) {
    void *storage = encoder->custom_types;
    const sxml_status status = grow_array(
        encoder->allocator,
        &(sxml_array_grow_request){.elements = &storage,
                                   .element_count = encoder->custom_type_count,
                                   .element_capacity = &encoder->custom_type_capacity,
                                   .element_size = sizeof(sxml_type_identifier),
                                   .element_alignment = alignof(sxml_type_identifier)});
    encoder->custom_types = (sxml_type_identifier *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    encoder->custom_types[encoder->custom_type_count] = type;
    encoder->custom_type_count += 1U;
    return SXML_STATUS_OK;
}

typedef struct sxml_type_work_frame {
    sxml_type_identifier type;
    bool children_pushed;
} sxml_type_work_frame;

typedef struct sxml_type_work_stack {
    sxml_allocator allocator;
    sxml_type_work_frame *frames;
    size_t frame_count;
    size_t frame_capacity;
} sxml_type_work_stack;

static sxml_status push_type_work(sxml_type_work_stack *stack, sxml_type_work_frame frame) {
    if (frame.type.index < SXML_TYPE_BUILTIN_COUNT) {
        return SXML_STATUS_OK;
    }
    void *storage = stack->frames;
    const sxml_status status = grow_array(
        stack->allocator,
        &(sxml_array_grow_request){.elements = &storage,
                                   .element_count = stack->frame_count,
                                   .element_capacity = &stack->frame_capacity,
                                   .element_size = sizeof(sxml_type_work_frame),
                                   .element_alignment = alignof(sxml_type_work_frame)});
    stack->frames = (sxml_type_work_frame *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    stack->frames[stack->frame_count] = frame;
    stack->frame_count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status intern_name_test_symbols(sxml_program_encoder *encoder,
                                            sxml_name_test name_test) {
    uint32_t ignored = 0;
    switch (name_test.name_test_kind) {
    case SXML_NAME_TEST_KIND_ANY_NAME:
    case SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD:
        return SXML_STATUS_OK;
    case SXML_NAME_TEST_KIND_EXPANDED_NAME:
        return sxml_program_encoder_intern_name(encoder, name_test.expanded_name, &ignored);
    case SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD:
        return sxml_program_encoder_intern_uri(encoder, name_test.namespace_uri, &ignored);
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status push_type_dependencies(sxml_program_encoder *encoder,
                                          const sxml_type_description *description,
                                          sxml_type_work_stack *stack) {
    uint32_t ignored = 0;
    sxml_status status = sxml_program_encoder_intern_name(encoder, description->type_name, &ignored);
    if (status == SXML_STATUS_OK) {
        status = push_type_work(
            stack, (sxml_type_work_frame){.type = description->base_type, .children_pushed = false});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (description->variety) {
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
    case SXML_TYPE_VARIETY_ATOMIC:
    case SXML_TYPE_VARIETY_ANY_ITEM:
    case SXML_TYPE_VARIETY_ENUMERATION:
        return SXML_STATUS_OK;
    case SXML_TYPE_VARIETY_COMPLEX:
        return push_type_work(
            stack,
            (sxml_type_work_frame){.type = description->variety_details.complex_type.simple_content_type,
                                   .children_pushed = false});
    case SXML_TYPE_VARIETY_LIST:
        return push_type_work(
            stack, (sxml_type_work_frame){.type = description->variety_details.list_item_type,
                                          .children_pushed = false});
    case SXML_TYPE_VARIETY_UNION:
    case SXML_TYPE_VARIETY_CHOICE: {
        const sxml_type_identifier_view members = description->variety_details.member_types;
        for (size_t member_index = 0;
             status == SXML_STATUS_OK && member_index < members.type_identifier_count;
             member_index += 1U) {
            status = push_type_work(
                stack,
                (sxml_type_work_frame){.type = members.type_identifiers[member_index],
                                       .children_pushed = false});
        }
        return status;
    }
    case SXML_TYPE_VARIETY_NODE_TEST: {
        const sxml_node_test *node_test = &description->variety_details.node_test;
        status = intern_name_test_symbols(encoder, node_test->name_test);
        if (status == SXML_STATUS_OK) {
            status = push_type_work(
                stack,
                (sxml_type_work_frame){.type = node_test->type_annotation,
                                       .children_pushed = false});
        }
        if (status == SXML_STATUS_OK) {
            status = push_type_work(
                stack,
                (sxml_type_work_frame){.type = node_test->document_element_test,
                                       .children_pushed = false});
        }
        return status;
    }
    case SXML_TYPE_VARIETY_JSON_NODE_TEST: {
        const sxml_json_node_test *json_test = &description->variety_details.json_node_test;
        status = push_type_work(
            stack, (sxml_type_work_frame){.type = json_test->key_type, .children_pushed = false});
        if (status == SXML_STATUS_OK && json_test->has_value_type) {
            status = push_type_work(
                stack,
                (sxml_type_work_frame){.type = json_test->value_type.item_type,
                                       .children_pushed = false});
        }
        return status;
    }
    case SXML_TYPE_VARIETY_FUNCTION: {
        const sxml_function_type *function_type = &description->variety_details.function_type;
        if (function_type->is_any_function) {
            return SXML_STATUS_OK;
        }
        status = push_type_work(
            stack,
            (sxml_type_work_frame){.type = function_type->result_type.item_type,
                                   .children_pushed = false});
        for (size_t param_index = 0;
             status == SXML_STATUS_OK &&
             param_index < function_type->parameter_types.sequence_type_count;
             param_index += 1U) {
            status = push_type_work(
                stack,
                (sxml_type_work_frame){
                    .type = function_type->parameter_types.sequence_types[param_index].item_type,
                    .children_pushed = false});
        }
        return status;
    }
    case SXML_TYPE_VARIETY_MAP: {
        const sxml_map_type *map_type = &description->variety_details.map_type;
        if (map_type->is_any_map) {
            return SXML_STATUS_OK;
        }
        status = push_type_work(
            stack, (sxml_type_work_frame){.type = map_type->key_type, .children_pushed = false});
        if (status == SXML_STATUS_OK) {
            status = push_type_work(
                stack,
                (sxml_type_work_frame){.type = map_type->value_type.item_type,
                                       .children_pushed = false});
        }
        return status;
    }
    case SXML_TYPE_VARIETY_ARRAY: {
        const sxml_array_type *array_type = &description->variety_details.array_type;
        if (array_type->is_any_array) {
            return SXML_STATUS_OK;
        }
        return push_type_work(
            stack,
            (sxml_type_work_frame){.type = array_type->member_type.item_type,
                                   .children_pushed = false});
    }
    case SXML_TYPE_VARIETY_RECORD: {
        const sxml_record_type *record_type = &description->variety_details.record_type;
        if (record_type->is_any_record) {
            return SXML_STATUS_OK;
        }
        for (size_t field_index = 0;
             status == SXML_STATUS_OK &&
             field_index < record_type->record_fields.record_field_count;
             field_index += 1U) {
            status = push_type_work(
                stack,
                (sxml_type_work_frame){
                    .type = record_type->record_fields.record_fields[field_index].field_type.item_type,
                    .children_pushed = false});
        }
        return status;
    }
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

sxml_status sxml_program_encoder_intern_type(sxml_program_encoder *encoder,
                                             sxml_type_identifier type, uint32_t *encoded_id) {
    if (type.index < SXML_TYPE_BUILTIN_COUNT) {
        *encoded_id = type.index;
        return SXML_STATUS_OK;
    }
    if (find_custom_type(encoder, type, encoded_id)) {
        return SXML_STATUS_OK;
    }
    sxml_type_work_stack stack = {
        .allocator = encoder->allocator, .frames = NULL, .frame_count = 0, .frame_capacity = 0};
    sxml_status status =
        push_type_work(&stack, (sxml_type_work_frame){.type = type, .children_pushed = false});
    while (status == SXML_STATUS_OK && stack.frame_count > 0) {
        stack.frame_count -= 1U;
        const sxml_type_work_frame frame = stack.frames[stack.frame_count];
        uint32_t existing = 0;
        if (find_custom_type(encoder, frame.type, &existing)) {
            continue;
        }
        sxml_type_description description;
        status = sxml_type_registry_describe_type(encoder->processor->type_registry, frame.type,
                                                  &description);
        if (status != SXML_STATUS_OK) {
            break;
        }
        const bool is_nominative_record = description.variety == SXML_TYPE_VARIETY_RECORD &&
                                          description.variety_details.record_type.is_nominative;
        if (is_nominative_record) {
            /* Nominative records may be recursive: assign ID first so field
               references break cycles cleanly. */
            status = append_custom_type(encoder, frame.type);
            if (status == SXML_STATUS_OK) {
                status = push_type_dependencies(encoder, &description, &stack);
            }
        } else if (!frame.children_pushed) {
            status = push_type_work(
                &stack, (sxml_type_work_frame){.type = frame.type, .children_pushed = true});
            if (status == SXML_STATUS_OK) {
                status = push_type_dependencies(encoder, &description, &stack);
            }
        } else {
            status = append_custom_type(encoder, frame.type);
        }
    }
    sxml_allocator_release(stack.allocator, stack.frames);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!find_custom_type(encoder, type, encoded_id)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_program_encoder_intern_native(sxml_program_encoder *encoder,
                                               const sxml_native_function *native_function,
                                               uint32_t *encoded_id) {
    if (native_function == NULL) {
        *encoded_id = 0;
        return SXML_STATUS_OK;
    }
    for (size_t symbol_index = 0; symbol_index < encoder->native_symbol_count;
         symbol_index += 1U) {
        if (encoder->native_functions[symbol_index] == native_function) {
            *encoded_id = (uint32_t)symbol_index + 1U;
            return SXML_STATUS_OK;
        }
    }
    sxml_native_symbol_encoding encoding = {0};
    sxml_status status = sxml_native_symbol_encode(
        &(sxml_native_symbol_context){.table = encoder->symbol_table,
                                      .processor = encoder->processor},
        native_function, &encoding);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t function_capacity = encoder->native_symbol_capacity;
    void *functions_storage = (void *)encoder->native_functions;
    status = grow_array(
        encoder->allocator,
        &(sxml_array_grow_request){.elements = &functions_storage,
                                   .element_count = encoder->native_symbol_count,
                                   .element_capacity = &function_capacity,
                                   .element_size = sizeof(const sxml_native_function *),
                                   .element_alignment = alignof(const sxml_native_function *)});
    encoder->native_functions = (const sxml_native_function **)functions_storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t symbol_capacity = encoder->native_symbol_capacity;
    void *symbols_storage = encoder->native_symbols;
    status = grow_array(
        encoder->allocator,
        &(sxml_array_grow_request){.elements = &symbols_storage,
                                   .element_count = encoder->native_symbol_count,
                                   .element_capacity = &symbol_capacity,
                                   .element_size = sizeof(sxml_native_symbol),
                                   .element_alignment = alignof(sxml_native_symbol)});
    encoder->native_symbols = (sxml_native_symbol *)symbols_storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    encoder->native_symbol_capacity = symbol_capacity;
    encoder->native_functions[encoder->native_symbol_count] = native_function;
    encoder->native_symbols[encoder->native_symbol_count] = encoding.symbol;
    encoder->native_symbol_count += 1U;
    encoder->required_optional_features_mask |= encoding.optional_feature_bit;
    *encoded_id = (uint32_t)encoder->native_symbol_count;
    return SXML_STATUS_OK;
}

static sxml_status write_encoded_uri_id(const sxml_program_encoder *encoder,
                                        sxml_binary_writer *writer,
                                        sxml_namespace_uri_identifier uri) {
    if (uri.index < SXML_NAMESPACE_WELL_KNOWN_COUNT) {
        return sxml_binary_write_varuint(writer, uri.index);
    }
    for (size_t uri_index = 0; uri_index < encoder->custom_uri_count; uri_index += 1U) {
        if (encoder->custom_uris[uri_index].index == uri.index) {
            return sxml_binary_write_varuint(writer,
                                             SXML_NAMESPACE_WELL_KNOWN_COUNT + (uint64_t)uri_index);
        }
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status write_encoded_name_id(const sxml_program_encoder *encoder,
                                         sxml_binary_writer *writer, sxml_name_identifier name) {
    if (name.index == 0) {
        return sxml_binary_write_varuint(writer, 0);
    }
    for (size_t name_index = 0; name_index < encoder->name_count; name_index += 1U) {
        if (encoder->names[name_index].index == name.index) {
            return sxml_binary_write_varuint(writer, (uint64_t)name_index + 1U);
        }
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status write_encoded_type_id(const sxml_program_encoder *encoder,
                                         sxml_binary_writer *writer, sxml_type_identifier type) {
    if (type.index < SXML_TYPE_BUILTIN_COUNT) {
        return sxml_binary_write_varuint(writer, type.index);
    }
    uint32_t encoded_id = 0;
    if (find_custom_type(encoder, type, &encoded_id)) {
        return sxml_binary_write_varuint(writer, encoded_id);
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status write_encoded_sequence_type(const sxml_program_encoder *encoder,
                                               sxml_binary_writer *writer,
                                               sxml_sequence_type sequence_type) {
    sxml_status status = write_encoded_type_id(encoder, writer, sequence_type.item_type);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(writer, (uint8_t)sequence_type.occurrence);
    }
    return status;
}

static sxml_status write_encoded_name_test(const sxml_program_encoder *encoder,
                                           sxml_binary_writer *writer, sxml_name_test name_test) {
    sxml_status status = sxml_binary_write_uint8(writer, (uint8_t)name_test.name_test_kind);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (name_test.name_test_kind) {
    case SXML_NAME_TEST_KIND_ANY_NAME:
        return SXML_STATUS_OK;
    case SXML_NAME_TEST_KIND_EXPANDED_NAME:
        return write_encoded_name_id(encoder, writer, name_test.expanded_name);
    case SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD:
        return write_encoded_uri_id(encoder, writer, name_test.namespace_uri);
    case SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD:
        return sxml_binary_write_view(writer, name_test.local_name);
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status write_custom_type_entry(const sxml_program_encoder *encoder,
                                           sxml_binary_writer *writer, sxml_type_identifier type) {
    sxml_type_description description;
    sxml_status status = sxml_type_registry_describe_type(encoder->processor->type_registry, type,
                                                          &description);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(writer, (uint8_t)description.variety);
    }
    if (status == SXML_STATUS_OK) {
        status = write_encoded_name_id(encoder, writer, description.type_name);
    }
    if (status == SXML_STATUS_OK) {
        status = write_encoded_type_id(encoder, writer, description.base_type);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (description.variety) {
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
    case SXML_TYPE_VARIETY_ANY_ITEM:
    case SXML_TYPE_VARIETY_ATOMIC:
        break;
    case SXML_TYPE_VARIETY_COMPLEX:
        status = sxml_binary_write_uint8(
            writer, (uint8_t)description.variety_details.complex_type.content_type_variety);
        if (status == SXML_STATUS_OK) {
            status = write_encoded_type_id(
                encoder, writer, description.variety_details.complex_type.simple_content_type);
        }
        break;
    case SXML_TYPE_VARIETY_LIST:
        status = write_encoded_type_id(encoder, writer, description.variety_details.list_item_type);
        break;
    case SXML_TYPE_VARIETY_UNION:
    case SXML_TYPE_VARIETY_CHOICE: {
        const sxml_type_identifier_view members = description.variety_details.member_types;
        status = sxml_binary_write_varuint(writer, (uint64_t)members.type_identifier_count);
        for (size_t member_index = 0;
             status == SXML_STATUS_OK && member_index < members.type_identifier_count;
             member_index += 1U) {
            status = write_encoded_type_id(encoder, writer, members.type_identifiers[member_index]);
        }
        break;
    }
    case SXML_TYPE_VARIETY_NODE_TEST: {
        const sxml_node_test *node_test = &description.variety_details.node_test;
        const uint8_t flags = (uint8_t)((node_test->allows_nilled ? 1U : 0U) |
                                        (node_test->is_schema_declaration ? 2U : 0U));
        status = sxml_binary_write_uint8(writer, (uint8_t)node_test->node_kind);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(writer, flags);
        }
        if (status == SXML_STATUS_OK) {
            status = write_encoded_name_test(encoder, writer, node_test->name_test);
        }
        if (status == SXML_STATUS_OK) {
            status = write_encoded_type_id(encoder, writer, node_test->type_annotation);
        }
        if (status == SXML_STATUS_OK) {
            status = write_encoded_type_id(encoder, writer, node_test->document_element_test);
        }
        break;
    }
    case SXML_TYPE_VARIETY_JSON_NODE_TEST: {
        const sxml_json_node_test *json_test = &description.variety_details.json_node_test;
        status = sxml_binary_write_uint8(writer, (uint8_t)json_test->key_constraint);
        if (status == SXML_STATUS_OK) {
            status = write_encoded_type_id(encoder, writer, json_test->key_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(writer, json_test->key_lexical_form);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(writer, json_test->has_value_type ? 1U : 0U);
        }
        if (status == SXML_STATUS_OK && json_test->has_value_type) {
            status = write_encoded_sequence_type(encoder, writer, json_test->value_type);
        }
        break;
    }
    case SXML_TYPE_VARIETY_FUNCTION: {
        const sxml_function_type *function_type = &description.variety_details.function_type;
        status = sxml_binary_write_uint8(writer, function_type->is_any_function ? 1U : 0U);
        if (status == SXML_STATUS_OK && !function_type->is_any_function) {
            status = sxml_binary_write_varuint(
                writer, (uint64_t)function_type->parameter_types.sequence_type_count);
            for (size_t param_index = 0;
                 status == SXML_STATUS_OK &&
                 param_index < function_type->parameter_types.sequence_type_count;
                 param_index += 1U) {
                status = write_encoded_sequence_type(
                    encoder, writer, function_type->parameter_types.sequence_types[param_index]);
            }
            if (status == SXML_STATUS_OK) {
                status = write_encoded_sequence_type(encoder, writer, function_type->result_type);
            }
        }
        break;
    }
    case SXML_TYPE_VARIETY_MAP: {
        const sxml_map_type *map_type = &description.variety_details.map_type;
        status = sxml_binary_write_uint8(writer, map_type->is_any_map ? 1U : 0U);
        if (status == SXML_STATUS_OK && !map_type->is_any_map) {
            status = write_encoded_type_id(encoder, writer, map_type->key_type);
            if (status == SXML_STATUS_OK) {
                status = write_encoded_sequence_type(encoder, writer, map_type->value_type);
            }
        }
        break;
    }
    case SXML_TYPE_VARIETY_ARRAY: {
        const sxml_array_type *array_type = &description.variety_details.array_type;
        status = sxml_binary_write_uint8(writer, array_type->is_any_array ? 1U : 0U);
        if (status == SXML_STATUS_OK && !array_type->is_any_array) {
            status = write_encoded_sequence_type(encoder, writer, array_type->member_type);
        }
        break;
    }
    case SXML_TYPE_VARIETY_RECORD: {
        const sxml_record_type *record_type = &description.variety_details.record_type;
        const uint8_t flags = (uint8_t)((record_type->is_any_record ? 1U : 0U) |
                                        (record_type->is_nominative ? 2U : 0U));
        status = sxml_binary_write_uint8(writer, flags);
        if (status == SXML_STATUS_OK && !record_type->is_any_record) {
            status = sxml_binary_write_varuint(
                writer, (uint64_t)record_type->record_fields.record_field_count);
            for (size_t field_index = 0;
                 status == SXML_STATUS_OK &&
                 field_index < record_type->record_fields.record_field_count;
                 field_index += 1U) {
                const sxml_record_field *field =
                    &record_type->record_fields.record_fields[field_index];
                status = sxml_binary_write_view(writer, field->field_name);
                if (status == SXML_STATUS_OK) {
                    status = write_encoded_sequence_type(encoder, writer, field->field_type);
                }
            }
        }
        break;
    }
    case SXML_TYPE_VARIETY_ENUMERATION: {
        const sxml_byte_view_list values = description.variety_details.enumeration_values;
        status = sxml_binary_write_varuint(writer, (uint64_t)values.byte_view_count);
        for (size_t value_index = 0;
             status == SXML_STATUS_OK && value_index < values.byte_view_count; value_index += 1U) {
            status = sxml_binary_write_view(writer, values.byte_views[value_index]);
        }
        break;
    }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, (uint64_t)description.facets.facet_count);
        for (size_t facet_index = 0;
             status == SXML_STATUS_OK && facet_index < description.facets.facet_count;
             facet_index += 1U) {
            const sxml_facet *facet = &description.facets.facets[facet_index];
            status = sxml_binary_write_uint8(writer, (uint8_t)facet->facet_kind);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_view(writer, facet->value);
            }
        }
    }
    return status;
}

static sxml_status write_relocation_tables(const sxml_program_encoder *encoder,
                                           sxml_binary_writer *writer) {
    /* 1. Custom namespace URIs. */
    sxml_status status = sxml_binary_write_varuint(writer, (uint64_t)encoder->custom_uri_count);
    for (size_t uri_index = 0; status == SXML_STATUS_OK && uri_index < encoder->custom_uri_count;
         uri_index += 1U) {
        sxml_byte_view text = {.bytes = NULL, .byte_count = 0};
        status = sxml_name_pool_get_namespace_uri(encoder->processor->name_pool,
                                                  encoder->custom_uris[uri_index], &text);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(writer, text);
        }
    }
    /* 2. Namespace prefixes. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, (uint64_t)encoder->prefix_count);
    }
    for (size_t prefix_index = 0; status == SXML_STATUS_OK && prefix_index < encoder->prefix_count;
         prefix_index += 1U) {
        sxml_byte_view text = {.bytes = NULL, .byte_count = 0};
        status = sxml_name_pool_get_namespace_prefix(encoder->processor->name_pool,
                                                     encoder->prefixes[prefix_index], &text);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(writer, text);
        }
    }
    /* 3. Expanded names. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, (uint64_t)encoder->name_count);
    }
    for (size_t name_index = 0; status == SXML_STATUS_OK && name_index < encoder->name_count;
         name_index += 1U) {
        sxml_name_parts parts;
        status = sxml_name_pool_get_name_parts(encoder->processor->name_pool,
                                               encoder->names[name_index], &parts);
        if (status == SXML_STATUS_OK) {
            status = write_encoded_uri_id(encoder, writer, parts.namespace_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(writer, parts.local_name);
        }
    }
    /* 4. Custom types (in dependency order). */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, (uint64_t)encoder->custom_type_count);
    }
    for (size_t type_index = 0; status == SXML_STATUS_OK && type_index < encoder->custom_type_count;
         type_index += 1U) {
        status = write_custom_type_entry(encoder, writer, encoder->custom_types[type_index]);
    }
    /* 5. Native symbols. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, (uint64_t)encoder->native_symbol_count);
    }
    for (size_t symbol_index = 0;
         status == SXML_STATUS_OK && symbol_index < encoder->native_symbol_count;
         symbol_index += 1U) {
        const sxml_native_symbol symbol = encoder->native_symbols[symbol_index];
        status = sxml_binary_write_uint8(writer, (uint8_t)symbol.domain);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint16(writer, symbol.group_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint16(writer, symbol.row_index);
        }
    }
    return status;
}

sxml_status sxml_program_encoder_finish(sxml_program_encoder *encoder,
                                        const sxml_program_finish_request *request) {
    if (encoder == NULL || request == NULL || request->output_stream.operations == NULL ||
        request->output_stream.operations->write == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_binary_writer payload = {.allocator = encoder->allocator};
    sxml_status status = write_relocation_tables(encoder, &payload);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_bytes(
            &payload,
            (sxml_byte_view){.bytes = encoder->body.bytes, .byte_count = encoder->body.byte_count});
    }
    if (status == SXML_STATUS_OK && payload.byte_count > UINT32_MAX) {
        status = SXML_STATUS_LIMIT_EXCEEDED;
    }
    sxml_binary_writer header = {.allocator = encoder->allocator};
    if (status == SXML_STATUS_OK) {
        const uint64_t table_fingerprint =
            sxml_native_symbol_table_fingerprint(encoder->symbol_table);
        const uint64_t features_fingerprint = sxml_native_symbol_features_fingerprint(
            encoder->processor, encoder->required_optional_features_mask);
        const uint32_t checksum = compute_checksum(
            (sxml_byte_view){.bytes = payload.bytes, .byte_count = payload.byte_count});
        status = sxml_binary_write_bytes(
            &header,
            (sxml_byte_view){.bytes = sxml_program_magic, .byte_count = sizeof(sxml_program_magic)});
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint16(&header, SXML_PROGRAM_FORMAT_VERSION);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&header, (uint8_t)encoder->language);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&header, (uint8_t)request->code_format);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint16(&header, request->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint32(&header, encoder->required_optional_features_mask);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint64(&header, table_fingerprint);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint64(&header, features_fingerprint);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint32(&header, (uint32_t)payload.byte_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint32(&header, checksum);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = request->output_stream.operations->write(
            request->output_stream.state,
            (sxml_byte_view){.bytes = header.bytes, .byte_count = header.byte_count});
    }
    if (status == SXML_STATUS_OK && payload.byte_count > 0) {
        status = request->output_stream.operations->write(
            request->output_stream.state,
            (sxml_byte_view){.bytes = payload.bytes, .byte_count = payload.byte_count});
    }
    sxml_binary_writer_release(&header);
    sxml_binary_writer_release(&payload);
    return status;
}

/* ------------------------------------------------- Relocation decoder */

void sxml_program_decoder_release(sxml_program_decoder *decoder) {
    if (decoder == NULL) {
        return;
    }
    sxml_allocator_release(decoder->allocator, decoder->custom_uris);
    sxml_allocator_release(decoder->allocator, decoder->prefixes);
    sxml_allocator_release(decoder->allocator, decoder->names);
    sxml_allocator_release(decoder->allocator, decoder->custom_types);
    sxml_allocator_release(decoder->allocator, (void *)decoder->native_functions);
    memset(decoder, 0, sizeof(*decoder));
}

sxml_status sxml_program_decoder_resolve_uri(const sxml_program_decoder *decoder,
                                             uint32_t encoded_id,
                                             sxml_namespace_uri_identifier *uri) {
    if (encoded_id < SXML_NAMESPACE_WELL_KNOWN_COUNT) {
        *uri = (sxml_namespace_uri_identifier){.index = encoded_id};
        return SXML_STATUS_OK;
    }
    const size_t custom_index = (size_t)(encoded_id - SXML_NAMESPACE_WELL_KNOWN_COUNT);
    if (custom_index >= decoder->custom_uri_count) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *uri = decoder->custom_uris[custom_index];
    return SXML_STATUS_OK;
}

sxml_status sxml_program_decoder_resolve_prefix(const sxml_program_decoder *decoder,
                                                uint32_t encoded_id,
                                                sxml_namespace_prefix_identifier *prefix) {
    if (encoded_id == 0) {
        *prefix = (sxml_namespace_prefix_identifier){.index = 0};
        return SXML_STATUS_OK;
    }
    if ((size_t)encoded_id > decoder->prefix_count) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *prefix = decoder->prefixes[encoded_id - 1U];
    return SXML_STATUS_OK;
}

sxml_status sxml_program_decoder_resolve_name(const sxml_program_decoder *decoder,
                                              uint32_t encoded_id, sxml_name_identifier *name) {
    if (encoded_id == 0) {
        *name = (sxml_name_identifier){.index = 0};
        return SXML_STATUS_OK;
    }
    if ((size_t)encoded_id > decoder->name_count) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *name = decoder->names[encoded_id - 1U];
    return SXML_STATUS_OK;
}

sxml_status sxml_program_decoder_resolve_type(const sxml_program_decoder *decoder,
                                              uint32_t encoded_id, sxml_type_identifier *type) {
    if (encoded_id < SXML_TYPE_BUILTIN_COUNT) {
        *type = (sxml_type_identifier){.index = encoded_id};
        return SXML_STATUS_OK;
    }
    const size_t custom_index = (size_t)(encoded_id - SXML_TYPE_BUILTIN_COUNT);
    if (custom_index >= decoder->custom_type_count) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *type = decoder->custom_types[custom_index];
    return SXML_STATUS_OK;
}

sxml_status sxml_program_decoder_resolve_native(const sxml_program_decoder *decoder,
                                                uint32_t encoded_id,
                                                const sxml_native_function **native_function) {
    if (encoded_id == 0) {
        *native_function = NULL;
        return SXML_STATUS_OK;
    }
    if ((size_t)encoded_id > decoder->native_symbol_count) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *native_function = decoder->native_functions[encoded_id - 1U];
    return SXML_STATUS_OK;
}

typedef struct encoded_sequence_type {
    uint32_t item_type_id;
    sxml_occurrence occurrence;
} encoded_sequence_type;

typedef struct encoded_record_field {
    sxml_byte_view field_name;
    encoded_sequence_type field_type;
} encoded_record_field;

typedef struct decoded_type_spec {
    sxml_type_variety variety;
    sxml_name_identifier type_name;
    uint32_t base_type_id;
    sxml_content_type_variety content_type_variety;
    uint32_t simple_content_type_id;
    uint32_t list_item_type_id;
    uint32_t *member_type_ids;
    size_t member_type_count;
    sxml_node_kind node_kind;
    bool allows_nilled;
    bool is_schema_declaration;
    sxml_name_test name_test;
    uint32_t type_annotation_id;
    uint32_t document_element_test_id;
    sxml_json_key_constraint key_constraint;
    uint32_t key_type_id;
    sxml_byte_view key_lexical_form;
    bool has_value_type;
    encoded_sequence_type value_type;
    bool is_wildcard_composite;
    bool is_nominative_record;
    bool needs_field_definition;
    encoded_sequence_type *parameter_types;
    size_t parameter_type_count;
    encoded_sequence_type result_type;
    encoded_record_field *record_fields;
    size_t record_field_count;
    sxml_byte_view *enumeration_values;
    size_t enumeration_value_count;
    sxml_facet *facets;
    size_t facet_count;
} decoded_type_spec;

static void release_type_spec(sxml_allocator allocator, decoded_type_spec *spec) {
    sxml_allocator_release(allocator, spec->member_type_ids);
    sxml_allocator_release(allocator, spec->parameter_types);
    sxml_allocator_release(allocator, spec->record_fields);
    sxml_allocator_release(allocator, spec->enumeration_values);
    sxml_allocator_release(allocator, spec->facets);
}

static sxml_status read_encoded_sequence_type(sxml_binary_reader *reader,
                                              encoded_sequence_type *sequence_type) {
    uint8_t occurrence_byte = 0;
    sxml_status status = read_uint32_var(reader, &sequence_type->item_type_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(reader, &occurrence_byte);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (occurrence_byte > (uint8_t)SXML_OCCURRENCE_ZERO_OR_MORE) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    sequence_type->occurrence = (sxml_occurrence)occurrence_byte;
    return SXML_STATUS_OK;
}

static sxml_status read_decoded_name_test(const sxml_program_decoder *decoder,
                                          sxml_binary_reader *reader, sxml_name_test *name_test) {
    uint8_t kind_byte = 0;
    sxml_status status = sxml_binary_read_uint8(reader, &kind_byte);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (kind_byte > (uint8_t)SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    memset(name_test, 0, sizeof(*name_test));
    name_test->name_test_kind = (sxml_name_test_kind)kind_byte;
    switch (name_test->name_test_kind) {
    case SXML_NAME_TEST_KIND_ANY_NAME:
        return SXML_STATUS_OK;
    case SXML_NAME_TEST_KIND_EXPANDED_NAME: {
        uint32_t name_id = 0;
        status = read_uint32_var(reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(decoder, name_id, &name_test->expanded_name);
        }
        return status;
    }
    case SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD: {
        uint32_t uri_id = 0;
        status = read_uint32_var(reader, &uri_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_uri(decoder, uri_id, &name_test->namespace_uri);
        }
        return status;
    }
    case SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD:
        return sxml_binary_read_view(reader, &name_test->local_name);
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

static sxml_status read_type_spec(sxml_program_decoder *decoder, decoded_type_spec *spec) {
    memset(spec, 0, sizeof(*spec));
    uint8_t variety_byte = 0;
    uint32_t name_id = 0;
    sxml_status status = sxml_binary_read_uint8(&decoder->reader, &variety_byte);
    if (status == SXML_STATUS_OK && variety_byte > (uint8_t)SXML_TYPE_VARIETY_CHOICE) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    spec->variety = (sxml_type_variety)variety_byte;
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(&decoder->reader, &name_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_program_decoder_resolve_name(decoder, name_id, &spec->type_name);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(&decoder->reader, &spec->base_type_id);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (spec->variety) {
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
    case SXML_TYPE_VARIETY_ANY_ITEM:
    case SXML_TYPE_VARIETY_ATOMIC:
        break;
    case SXML_TYPE_VARIETY_COMPLEX: {
        uint8_t content_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &content_byte);
        if (status == SXML_STATUS_OK && content_byte > (uint8_t)SXML_CONTENT_TYPE_VARIETY_MIXED) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        spec->content_type_variety = (sxml_content_type_variety)content_byte;
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &spec->simple_content_type_id);
        }
        break;
    }
    case SXML_TYPE_VARIETY_LIST:
        status = read_uint32_var(&decoder->reader, &spec->list_item_type_id);
        break;
    case SXML_TYPE_VARIETY_UNION:
    case SXML_TYPE_VARIETY_CHOICE: {
        uint64_t count = 0;
        status = sxml_binary_read_varuint(&decoder->reader, &count);
        if (status == SXML_STATUS_OK && count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK && count > 0) {
            void *memory = NULL;
            status = sxml_allocator_allocate(
                decoder->allocator,
                (sxml_allocation_request){.byte_count = (size_t)count * sizeof(uint32_t),
                                          .alignment = alignof(uint32_t)},
                &memory);
            spec->member_type_ids = (uint32_t *)memory;
            spec->member_type_count = status == SXML_STATUS_OK ? (size_t)count : 0;
            for (size_t member_index = 0;
                 status == SXML_STATUS_OK && member_index < spec->member_type_count;
                 member_index += 1U) {
                status = read_uint32_var(&decoder->reader, &spec->member_type_ids[member_index]);
            }
        }
        break;
    }
    case SXML_TYPE_VARIETY_NODE_TEST: {
        uint8_t node_kind_byte = 0;
        uint8_t flags = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &node_kind_byte);
        if (status == SXML_STATUS_OK && node_kind_byte > (uint8_t)SXML_NODE_KIND_ANY) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        spec->node_kind = (sxml_node_kind)node_kind_byte;
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &flags);
        }
        spec->allows_nilled = (flags & 1U) != 0;
        spec->is_schema_declaration = (flags & 2U) != 0;
        if (status == SXML_STATUS_OK) {
            status = read_decoded_name_test(decoder, &decoder->reader, &spec->name_test);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &spec->type_annotation_id);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &spec->document_element_test_id);
        }
        break;
    }
    case SXML_TYPE_VARIETY_JSON_NODE_TEST: {
        uint8_t constraint_byte = 0;
        uint8_t has_value_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &constraint_byte);
        if (status == SXML_STATUS_OK &&
            constraint_byte > (uint8_t)SXML_JSON_KEY_CONSTRAINT_CONSTANT) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        spec->key_constraint = (sxml_json_key_constraint)constraint_byte;
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &spec->key_type_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &spec->key_lexical_form);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &has_value_byte);
        }
        spec->has_value_type = has_value_byte != 0;
        if (status == SXML_STATUS_OK && spec->has_value_type) {
            status = read_encoded_sequence_type(&decoder->reader, &spec->value_type);
        }
        break;
    }
    case SXML_TYPE_VARIETY_FUNCTION: {
        uint8_t any_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &any_byte);
        spec->is_wildcard_composite = any_byte != 0;
        if (status == SXML_STATUS_OK && !spec->is_wildcard_composite) {
            uint64_t count = 0;
            status = sxml_binary_read_varuint(&decoder->reader, &count);
            if (status == SXML_STATUS_OK && count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
                return SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK && count > 0) {
                void *memory = NULL;
                status = sxml_allocator_allocate(
                    decoder->allocator,
                    (sxml_allocation_request){.byte_count = (size_t)count *
                                                            sizeof(encoded_sequence_type),
                                              .alignment = alignof(encoded_sequence_type)},
                    &memory);
                spec->parameter_types = (encoded_sequence_type *)memory;
                spec->parameter_type_count = status == SXML_STATUS_OK ? (size_t)count : 0;
                for (size_t param_index = 0;
                     status == SXML_STATUS_OK && param_index < spec->parameter_type_count;
                     param_index += 1U) {
                    status = read_encoded_sequence_type(&decoder->reader,
                                                        &spec->parameter_types[param_index]);
                }
            }
            if (status == SXML_STATUS_OK) {
                status = read_encoded_sequence_type(&decoder->reader, &spec->result_type);
            }
        }
        break;
    }
    case SXML_TYPE_VARIETY_MAP: {
        uint8_t any_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &any_byte);
        spec->is_wildcard_composite = any_byte != 0;
        if (status == SXML_STATUS_OK && !spec->is_wildcard_composite) {
            status = read_uint32_var(&decoder->reader, &spec->key_type_id);
            if (status == SXML_STATUS_OK) {
                status = read_encoded_sequence_type(&decoder->reader, &spec->value_type);
            }
        }
        break;
    }
    case SXML_TYPE_VARIETY_ARRAY: {
        uint8_t any_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &any_byte);
        spec->is_wildcard_composite = any_byte != 0;
        if (status == SXML_STATUS_OK && !spec->is_wildcard_composite) {
            status = read_encoded_sequence_type(&decoder->reader, &spec->value_type);
        }
        break;
    }
    case SXML_TYPE_VARIETY_RECORD: {
        uint8_t flags = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &flags);
        spec->is_wildcard_composite = (flags & 1U) != 0;
        spec->is_nominative_record = (flags & 2U) != 0;
        if (status == SXML_STATUS_OK && !spec->is_wildcard_composite) {
            uint64_t count = 0;
            status = sxml_binary_read_varuint(&decoder->reader, &count);
            if (status == SXML_STATUS_OK && count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
                return SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK && count > 0) {
                void *memory = NULL;
                status = sxml_allocator_allocate(
                    decoder->allocator,
                    (sxml_allocation_request){.byte_count = (size_t)count *
                                                            sizeof(encoded_record_field),
                                              .alignment = alignof(encoded_record_field)},
                    &memory);
                spec->record_fields = (encoded_record_field *)memory;
                spec->record_field_count = status == SXML_STATUS_OK ? (size_t)count : 0;
                for (size_t field_index = 0;
                     status == SXML_STATUS_OK && field_index < spec->record_field_count;
                     field_index += 1U) {
                    status = sxml_binary_read_view(&decoder->reader,
                                                   &spec->record_fields[field_index].field_name);
                    if (status == SXML_STATUS_OK) {
                        status = read_encoded_sequence_type(
                            &decoder->reader, &spec->record_fields[field_index].field_type);
                    }
                }
            }
        }
        break;
    }
    case SXML_TYPE_VARIETY_ENUMERATION: {
        uint64_t count = 0;
        status = sxml_binary_read_varuint(&decoder->reader, &count);
        if (status == SXML_STATUS_OK && count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK && count > 0) {
            void *memory = NULL;
            status = sxml_allocator_allocate(
                decoder->allocator,
                (sxml_allocation_request){.byte_count = (size_t)count * sizeof(sxml_byte_view),
                                          .alignment = alignof(sxml_byte_view)},
                &memory);
            spec->enumeration_values = (sxml_byte_view *)memory;
            spec->enumeration_value_count = status == SXML_STATUS_OK ? (size_t)count : 0;
            for (size_t value_index = 0;
                 status == SXML_STATUS_OK && value_index < spec->enumeration_value_count;
                 value_index += 1U) {
                status =
                    sxml_binary_read_view(&decoder->reader, &spec->enumeration_values[value_index]);
            }
        }
        break;
    }
    }
    if (status == SXML_STATUS_OK) {
        uint64_t facet_count = 0;
        status = sxml_binary_read_varuint(&decoder->reader, &facet_count);
        if (status == SXML_STATUS_OK && facet_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK && facet_count > 0) {
            void *memory = NULL;
            status = sxml_allocator_allocate(
                decoder->allocator,
                (sxml_allocation_request){.byte_count = (size_t)facet_count * sizeof(sxml_facet),
                                          .alignment = alignof(sxml_facet)},
                &memory);
            spec->facets = (sxml_facet *)memory;
            spec->facet_count = status == SXML_STATUS_OK ? (size_t)facet_count : 0;
            for (size_t facet_index = 0;
                 status == SXML_STATUS_OK && facet_index < spec->facet_count; facet_index += 1U) {
                uint8_t facet_kind_byte = 0;
                status = sxml_binary_read_uint8(&decoder->reader, &facet_kind_byte);
                if (status == SXML_STATUS_OK &&
                    facet_kind_byte > (uint8_t)SXML_FACET_KIND_EXPLICIT_TIMEZONE) {
                    return SXML_STATUS_MALFORMED_INPUT;
                }
                spec->facets[facet_index].facet_kind = (sxml_facet_kind)facet_kind_byte;
                if (status == SXML_STATUS_OK) {
                    status =
                        sxml_binary_read_view(&decoder->reader, &spec->facets[facet_index].value);
                }
            }
        }
    }
    return status;
}

static sxml_status resolve_sequence_type(const sxml_program_decoder *decoder,
                                         encoded_sequence_type encoded,
                                         sxml_sequence_type *resolved) {
    const sxml_status status =
        sxml_program_decoder_resolve_type(decoder, encoded.item_type_id, &resolved->item_type);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    resolved->occurrence = encoded.occurrence;
    return SXML_STATUS_OK;
}

static sxml_status register_non_nominative_type(sxml_program_decoder *decoder,
                                                const decoded_type_spec *spec,
                                                sxml_type_identifier *registered) {
    sxml_type_description description;
    memset(&description, 0, sizeof(description));
    description.variety = spec->variety;
    description.type_name = spec->type_name;
    sxml_status status =
        sxml_program_decoder_resolve_type(decoder, spec->base_type_id, &description.base_type);
    description.facets = (sxml_facet_view){.facets = spec->facets, .facet_count = spec->facet_count};

    sxml_type_identifier *members_storage = NULL;
    sxml_sequence_type *parameters_storage = NULL;
    sxml_record_field *fields_storage = NULL;

    if (status == SXML_STATUS_OK) {
        switch (spec->variety) {
        case SXML_TYPE_VARIETY_ANY_SIMPLE:
        case SXML_TYPE_VARIETY_ANY_ITEM:
            status = SXML_STATUS_MALFORMED_INPUT;
            break;
        case SXML_TYPE_VARIETY_ATOMIC:
            break;
        case SXML_TYPE_VARIETY_COMPLEX:
            description.variety_details.complex_type.content_type_variety =
                spec->content_type_variety;
            status = sxml_program_decoder_resolve_type(
                decoder, spec->simple_content_type_id,
                &description.variety_details.complex_type.simple_content_type);
            break;
        case SXML_TYPE_VARIETY_LIST:
            status = sxml_program_decoder_resolve_type(
                decoder, spec->list_item_type_id, &description.variety_details.list_item_type);
            break;
        case SXML_TYPE_VARIETY_UNION:
        case SXML_TYPE_VARIETY_CHOICE:
            if (spec->member_type_count > 0) {
                void *memory = NULL;
                status = sxml_allocator_allocate(
                    decoder->allocator,
                    (sxml_allocation_request){.byte_count = spec->member_type_count *
                                                            sizeof(sxml_type_identifier),
                                              .alignment = alignof(sxml_type_identifier)},
                    &memory);
                members_storage = (sxml_type_identifier *)memory;
                for (size_t member_index = 0;
                     status == SXML_STATUS_OK && member_index < spec->member_type_count;
                     member_index += 1U) {
                    status = sxml_program_decoder_resolve_type(decoder,
                                                               spec->member_type_ids[member_index],
                                                               &members_storage[member_index]);
                }
                description.variety_details.member_types =
                    (sxml_type_identifier_view){.type_identifiers = members_storage,
                                                .type_identifier_count = spec->member_type_count};
            }
            break;
        case SXML_TYPE_VARIETY_NODE_TEST:
            description.variety_details.node_test.node_kind = spec->node_kind;
            description.variety_details.node_test.allows_nilled = spec->allows_nilled;
            description.variety_details.node_test.is_schema_declaration = spec->is_schema_declaration;
            description.variety_details.node_test.name_test = spec->name_test;
            status = sxml_program_decoder_resolve_type(
                decoder, spec->type_annotation_id,
                &description.variety_details.node_test.type_annotation);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_type(
                    decoder, spec->document_element_test_id,
                    &description.variety_details.node_test.document_element_test);
            }
            break;
        case SXML_TYPE_VARIETY_JSON_NODE_TEST:
            description.variety_details.json_node_test.key_constraint = spec->key_constraint;
            description.variety_details.json_node_test.key_lexical_form = spec->key_lexical_form;
            description.variety_details.json_node_test.has_value_type = spec->has_value_type;
            status = sxml_program_decoder_resolve_type(
                decoder, spec->key_type_id, &description.variety_details.json_node_test.key_type);
            if (status == SXML_STATUS_OK && spec->has_value_type) {
                status = resolve_sequence_type(
                    decoder, spec->value_type,
                    &description.variety_details.json_node_test.value_type);
            }
            break;
        case SXML_TYPE_VARIETY_FUNCTION:
            description.variety_details.function_type.is_any_function = spec->is_wildcard_composite;
            if (!spec->is_wildcard_composite) {
                if (spec->parameter_type_count > 0) {
                    void *memory = NULL;
                    status = sxml_allocator_allocate(
                        decoder->allocator,
                        (sxml_allocation_request){.byte_count = spec->parameter_type_count *
                                                                sizeof(sxml_sequence_type),
                                                  .alignment = alignof(sxml_sequence_type)},
                        &memory);
                    parameters_storage = (sxml_sequence_type *)memory;
                    for (size_t param_index = 0;
                         status == SXML_STATUS_OK && param_index < spec->parameter_type_count;
                         param_index += 1U) {
                        status = resolve_sequence_type(decoder, spec->parameter_types[param_index],
                                                       &parameters_storage[param_index]);
                    }
                    description.variety_details.function_type.parameter_types =
                        (sxml_sequence_type_view){.sequence_types = parameters_storage,
                                                  .sequence_type_count =
                                                      spec->parameter_type_count};
                }
                if (status == SXML_STATUS_OK) {
                    status = resolve_sequence_type(
                        decoder, spec->result_type,
                        &description.variety_details.function_type.result_type);
                }
            }
            break;
        case SXML_TYPE_VARIETY_MAP:
            description.variety_details.map_type.is_any_map = spec->is_wildcard_composite;
            if (!spec->is_wildcard_composite) {
                status = sxml_program_decoder_resolve_type(
                    decoder, spec->key_type_id, &description.variety_details.map_type.key_type);
                if (status == SXML_STATUS_OK) {
                    status = resolve_sequence_type(
                        decoder, spec->value_type,
                        &description.variety_details.map_type.value_type);
                }
            }
            break;
        case SXML_TYPE_VARIETY_ARRAY:
            description.variety_details.array_type.is_any_array = spec->is_wildcard_composite;
            if (!spec->is_wildcard_composite) {
                status = resolve_sequence_type(
                    decoder, spec->value_type,
                    &description.variety_details.array_type.member_type);
            }
            break;
        case SXML_TYPE_VARIETY_RECORD:
            description.variety_details.record_type.is_any_record = spec->is_wildcard_composite;
            description.variety_details.record_type.is_nominative = false;
            if (!spec->is_wildcard_composite && spec->record_field_count > 0) {
                void *memory = NULL;
                status = sxml_allocator_allocate(
                    decoder->allocator,
                    (sxml_allocation_request){.byte_count = spec->record_field_count *
                                                            sizeof(sxml_record_field),
                                              .alignment = alignof(sxml_record_field)},
                    &memory);
                fields_storage = (sxml_record_field *)memory;
                for (size_t field_index = 0;
                     status == SXML_STATUS_OK && field_index < spec->record_field_count;
                     field_index += 1U) {
                    fields_storage[field_index].field_name =
                        spec->record_fields[field_index].field_name;
                    status = resolve_sequence_type(decoder,
                                                   spec->record_fields[field_index].field_type,
                                                   &fields_storage[field_index].field_type);
                }
                description.variety_details.record_type.record_fields =
                    (sxml_record_field_view){.record_fields = fields_storage,
                                             .record_field_count = spec->record_field_count};
            }
            break;
        case SXML_TYPE_VARIETY_ENUMERATION:
            description.variety_details.enumeration_values =
                (sxml_byte_view_list){.byte_views = spec->enumeration_values,
                                      .byte_view_count = spec->enumeration_value_count};
            break;
        }
    }

    if (status == SXML_STATUS_OK) {
        const bool is_schema_type = spec->variety == SXML_TYPE_VARIETY_COMPLEX ||
                                    spec->variety == SXML_TYPE_VARIETY_ATOMIC ||
                                    spec->variety == SXML_TYPE_VARIETY_LIST ||
                                    spec->variety == SXML_TYPE_VARIETY_UNION;
        status = is_schema_type
                     ? sxml_type_registry_register_schema_type(decoder->processor->type_registry,
                                                               &description, registered)
                     : sxml_type_registry_register_item_type(decoder->processor->type_registry,
                                                             &description, registered);
        if (status == SXML_STATUS_INVALID_ARGUMENT) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
    }
    sxml_allocator_release(decoder->allocator, members_storage);
    sxml_allocator_release(decoder->allocator, parameters_storage);
    sxml_allocator_release(decoder->allocator, fields_storage);
    return status;
}

static sxml_status define_nominative_record_fields(sxml_program_decoder *decoder,
                                                   sxml_type_identifier record_type,
                                                   const decoded_type_spec *spec) {
    sxml_record_field *fields = NULL;
    sxml_status status = SXML_STATUS_OK;
    if (spec->record_field_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = spec->record_field_count *
                                                    sizeof(sxml_record_field),
                                      .alignment = alignof(sxml_record_field)},
            &memory);
        fields = (sxml_record_field *)memory;
        for (size_t field_index = 0;
             status == SXML_STATUS_OK && field_index < spec->record_field_count;
             field_index += 1U) {
            fields[field_index].field_name = spec->record_fields[field_index].field_name;
            status = resolve_sequence_type(decoder, spec->record_fields[field_index].field_type,
                                           &fields[field_index].field_type);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_type_registry_define_record_fields(
            decoder->processor->type_registry,
            &(sxml_record_definition){.record_type = record_type,
                                      .record_fields = {.record_fields = fields,
                                                        .record_field_count =
                                                            spec->record_field_count}});
        if (status == SXML_STATUS_INVALID_ARGUMENT) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
    }
    sxml_allocator_release(decoder->allocator, fields);
    return status;
}

static sxml_status decode_type_table(sxml_program_decoder *decoder) {
    uint64_t type_count = 0;
    sxml_status status = sxml_binary_read_varuint(&decoder->reader, &type_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (type_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (type_count == 0) {
        return SXML_STATUS_OK;
    }
    void *ids_memory = NULL;
    void *specs_memory = NULL;
    status = sxml_allocator_allocate(
        decoder->allocator,
        (sxml_allocation_request){.byte_count = (size_t)type_count * sizeof(sxml_type_identifier),
                                  .alignment = alignof(sxml_type_identifier)},
        &ids_memory);
    if (status == SXML_STATUS_OK) {
        memset(ids_memory, 0, (size_t)type_count * sizeof(sxml_type_identifier));
        decoder->custom_types = (sxml_type_identifier *)ids_memory;
        decoder->custom_type_count = (size_t)type_count;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)type_count * sizeof(decoded_type_spec),
                                      .alignment = alignof(decoded_type_spec)},
            &specs_memory);
    }
    decoded_type_spec *specs = (decoded_type_spec *)specs_memory;
    size_t read_count = 0;
    for (size_t type_index = 0; status == SXML_STATUS_OK && type_index < (size_t)type_count;
         type_index += 1U) {
        status = read_type_spec(decoder, &specs[type_index]);
        read_count = type_index + 1U;
    }
    /* Phase A: declare (or reuse existing) nominative record types. */
    for (size_t type_index = 0; status == SXML_STATUS_OK && type_index < (size_t)type_count;
         type_index += 1U) {
        decoded_type_spec *spec = &specs[type_index];
        if (spec->variety != SXML_TYPE_VARIETY_RECORD || !spec->is_nominative_record) {
            continue;
        }
        if (spec->type_name.index == 0) {
            status = SXML_STATUS_MALFORMED_INPUT;
            break;
        }
        sxml_type_identifier existing = {0};
        if (sxml_type_registry_find_type(decoder->processor->type_registry, spec->type_name,
                                         &existing)) {
            decoder->custom_types[type_index] = existing;
            spec->needs_field_definition = false;
        } else {
            status = sxml_type_registry_declare_nominative_record_type(
                decoder->processor->type_registry, spec->type_name,
                &decoder->custom_types[type_index]);
            spec->needs_field_definition = true;
        }
    }
    /* Phase B: register every non-nominative type in dependency order. */
    for (size_t type_index = 0; status == SXML_STATUS_OK && type_index < (size_t)type_count;
         type_index += 1U) {
        const decoded_type_spec *spec = &specs[type_index];
        if (spec->variety == SXML_TYPE_VARIETY_RECORD && spec->is_nominative_record) {
            continue;
        }
        status = register_non_nominative_type(decoder, spec, &decoder->custom_types[type_index]);
    }
    /* Phase C: define fields of newly declared nominative records. */
    for (size_t type_index = 0; status == SXML_STATUS_OK && type_index < (size_t)type_count;
         type_index += 1U) {
        const decoded_type_spec *spec = &specs[type_index];
        if (!spec->needs_field_definition) {
            continue;
        }
        status = define_nominative_record_fields(decoder, decoder->custom_types[type_index], spec);
    }
    for (size_t spec_index = 0; spec_index < read_count; spec_index += 1U) {
        release_type_spec(decoder->allocator, &specs[spec_index]);
    }
    sxml_allocator_release(decoder->allocator, specs);
    return status;
}

static sxml_status decode_relocation_tables(sxml_program_decoder *decoder) {
    /* 1. Custom namespace URIs. */
    uint64_t uri_count = 0;
    sxml_status status = sxml_binary_read_varuint(&decoder->reader, &uri_count);
    if (status == SXML_STATUS_OK && uri_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && uri_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)uri_count *
                                                    sizeof(sxml_namespace_uri_identifier),
                                      .alignment = alignof(sxml_namespace_uri_identifier)},
            &memory);
        decoder->custom_uris = (sxml_namespace_uri_identifier *)memory;
        decoder->custom_uri_count = status == SXML_STATUS_OK ? (size_t)uri_count : 0;
        for (size_t uri_index = 0;
             status == SXML_STATUS_OK && uri_index < decoder->custom_uri_count; uri_index += 1U) {
            sxml_byte_view text = {.bytes = NULL, .byte_count = 0};
            status = sxml_binary_read_view(&decoder->reader, &text);
            if (status == SXML_STATUS_OK) {
                status = sxml_name_pool_intern_namespace_uri(decoder->processor->name_pool, text,
                                                             &decoder->custom_uris[uri_index]);
            }
        }
    }
    /* 2. Prefixes. */
    uint64_t prefix_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &prefix_count);
    }
    if (status == SXML_STATUS_OK && prefix_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && prefix_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)prefix_count *
                                                    sizeof(sxml_namespace_prefix_identifier),
                                      .alignment = alignof(sxml_namespace_prefix_identifier)},
            &memory);
        decoder->prefixes = (sxml_namespace_prefix_identifier *)memory;
        decoder->prefix_count = status == SXML_STATUS_OK ? (size_t)prefix_count : 0;
        for (size_t prefix_index = 0;
             status == SXML_STATUS_OK && prefix_index < decoder->prefix_count; prefix_index += 1U) {
            sxml_byte_view text = {.bytes = NULL, .byte_count = 0};
            status = sxml_binary_read_view(&decoder->reader, &text);
            if (status == SXML_STATUS_OK) {
                status = sxml_name_pool_intern_namespace_prefix(decoder->processor->name_pool, text,
                                                                &decoder->prefixes[prefix_index]);
            }
        }
    }
    /* 3. Expanded names. */
    uint64_t name_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &name_count);
    }
    if (status == SXML_STATUS_OK && name_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && name_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)name_count *
                                                    sizeof(sxml_name_identifier),
                                      .alignment = alignof(sxml_name_identifier)},
            &memory);
        decoder->names = (sxml_name_identifier *)memory;
        decoder->name_count = status == SXML_STATUS_OK ? (size_t)name_count : 0;
        for (size_t name_index = 0; status == SXML_STATUS_OK && name_index < decoder->name_count;
             name_index += 1U) {
            uint32_t uri_id = 0;
            sxml_namespace_uri_identifier uri = {.index = 0};
            sxml_byte_view local_name = {.bytes = NULL, .byte_count = 0};
            status = read_uint32_var(&decoder->reader, &uri_id);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_uri(decoder, uri_id, &uri);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_view(&decoder->reader, &local_name);
            }
            if (status == SXML_STATUS_OK && local_name.byte_count == 0) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_name_pool_intern_name(
                    decoder->processor->name_pool,
                    &(sxml_name_request){.namespace_uri = uri, .local_name = local_name},
                    &decoder->names[name_index]);
            }
        }
    }
    /* 4. Custom types (3-phase). */
    if (status == SXML_STATUS_OK) {
        status = decode_type_table(decoder);
    }
    /* 5. Native symbols. */
    uint64_t symbol_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &symbol_count);
    }
    if (status == SXML_STATUS_OK && symbol_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && symbol_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)symbol_count *
                                                    sizeof(const sxml_native_function *),
                                      .alignment = alignof(const sxml_native_function *)},
            &memory);
        decoder->native_functions = (const sxml_native_function **)memory;
        decoder->native_symbol_count = status == SXML_STATUS_OK ? (size_t)symbol_count : 0;
        const sxml_native_symbol_context symbol_context = {.table = decoder->symbol_table,
                                                           .processor = decoder->processor};
        for (size_t symbol_index = 0;
             status == SXML_STATUS_OK && symbol_index < decoder->native_symbol_count;
             symbol_index += 1U) {
            uint8_t domain_byte = 0;
            uint16_t group_index = 0;
            uint16_t row_index = 0;
            status = sxml_binary_read_uint8(&decoder->reader, &domain_byte);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint16(&decoder->reader, &group_index);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint16(&decoder->reader, &row_index);
            }
            if (status == SXML_STATUS_OK &&
                domain_byte > (uint8_t)SXML_NATIVE_SYMBOL_DOMAIN_OPTIONAL_FEATURE_INTERNAL) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_native_symbol_decode(
                    &symbol_context,
                    (sxml_native_symbol){.domain = (sxml_native_symbol_domain)domain_byte,
                                         .group_index = group_index,
                                         .row_index = row_index},
                    &decoder->native_functions[symbol_index]);
            }
        }
    }
    return status;
}

sxml_status sxml_program_decoder_start(sxml_program_decoder *decoder,
                                       const sxml_program_decoder_configuration *configuration) {
    if (decoder == NULL || configuration == NULL || configuration->processor == NULL ||
        configuration->symbol_table == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    memset(decoder, 0, sizeof(*decoder));
    decoder->allocator = configuration->allocator;
    decoder->processor = configuration->processor;
    decoder->symbol_table = configuration->symbol_table;
    sxml_status status =
        parse_header(configuration->image_bytes, &decoder->header, &decoder->flags);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (decoder->header.language != configuration->expected_language) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (decoder->header.native_table_fingerprint !=
        sxml_native_symbol_table_fingerprint(configuration->symbol_table)) {
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    /* Verify every required optional feature is enabled on processor (D184). */
    const uint32_t feature_mask = decoder->header.required_optional_features_mask;
    for (size_t feature_index = 0; feature_index < SXML_OPTIONAL_FEATURE_KIND_COUNT;
         feature_index += 1U) {
        if ((feature_mask & ((uint32_t)1U << feature_index)) != 0 &&
            configuration->processor->optional_features.slots[feature_index].definition == NULL) {
            return SXML_STATUS_UNSUPPORTED_FEATURE;
        }
    }
    if (feature_mask != 0 &&
        decoder->header.features_fingerprint !=
            sxml_native_symbol_features_fingerprint(configuration->processor, feature_mask)) {
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    decoder->reader =
        (sxml_binary_reader){.bytes = configuration->image_bytes.bytes,
                             .byte_count = configuration->image_bytes.byte_count,
                             .offset = SXML_PROGRAM_HEADER_BYTE_COUNT};
    status = decode_relocation_tables(decoder);
    if (status != SXML_STATUS_OK) {
        sxml_program_decoder_release(decoder);
    }
    return status;
}

/* ------------------------------------------------- XDM sequence codec */

typedef enum program_sequence_tag {
    SXML_PROGRAM_SEQUENCE_TAG_EMPTY = 0,
    SXML_PROGRAM_SEQUENCE_TAG_SINGLE_ITEM = 1,
    SXML_PROGRAM_SEQUENCE_TAG_INTEGER_RANGE = 2,
    SXML_PROGRAM_SEQUENCE_TAG_DESCENDING_INTEGER_RANGE = 3,
    SXML_PROGRAM_SEQUENCE_TAG_ITEM_LIST = 4,
} program_sequence_tag;

typedef enum program_item_tag {
    SXML_PROGRAM_ITEM_TAG_ATOMIC = 0,
    SXML_PROGRAM_ITEM_TAG_MAP = 1,
    SXML_PROGRAM_ITEM_TAG_RECORD = 2,
    SXML_PROGRAM_ITEM_TAG_ARRAY = 3,
    SXML_PROGRAM_ITEM_TAG_NATIVE_FUNCTION = 4,
} program_item_tag;

typedef enum xdm_encode_frame_kind {
    SXML_XDM_ENCODE_FRAME_SEQUENCE,
    SXML_XDM_ENCODE_FRAME_ITEM,
} xdm_encode_frame_kind;

typedef struct xdm_encode_frame {
    xdm_encode_frame_kind kind;
    sxml_sequence sequence;
    sxml_item item;
} xdm_encode_frame;

typedef struct xdm_encode_stack {
    xdm_encode_frame *frames;
    size_t frame_count;
    size_t frame_capacity;
} xdm_encode_stack;

static sxml_status push_encode_frame(sxml_allocator allocator, xdm_encode_stack *stack,
                                     xdm_encode_frame frame) {
    if (stack->frame_count >= SXML_PROGRAM_MAX_NESTING_DEPTH) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    if (stack->frame_count == stack->frame_capacity) {
        const size_t next_capacity = stack->frame_capacity == 0 ? 16U : stack->frame_capacity * 2U;
        void *memory = NULL;
        const sxml_status status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = next_capacity * sizeof(xdm_encode_frame),
                                      .alignment = alignof(xdm_encode_frame)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (stack->frame_count > 0) {
            memcpy(memory, stack->frames, stack->frame_count * sizeof(xdm_encode_frame));
        }
        sxml_allocator_release(allocator, stack->frames);
        stack->frames = (xdm_encode_frame *)memory;
        stack->frame_capacity = next_capacity;
    }
    stack->frames[stack->frame_count] = frame;
    stack->frame_count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status encode_atomic_item(sxml_program_encoder *encoder, sxml_item item) {
    sxml_atomic_datum datum;
    memset(&datum, 0, sizeof(datum));
    sxml_status status = sxml_atomic_item_get_datum(item, &datum);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t type_id = 0;
    status = sxml_program_encoder_intern_type(encoder, sxml_item_get_type_annotation(item),
                                              &type_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)SXML_PROGRAM_ITEM_TAG_ATOMIC);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, type_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)datum.datum_kind);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (datum.datum_kind) {
    case SXML_DATUM_KIND_BOOLEAN:
        return sxml_binary_write_uint8(&encoder->body, datum.datum_details.boolean ? 1U : 0U);
    case SXML_DATUM_KIND_INTEGER:
        return sxml_binary_write_varsint(&encoder->body, datum.datum_details.integer);
    case SXML_DATUM_KIND_DECIMAL:
        return sxml_binary_write_view(&encoder->body, datum.datum_details.decimal_text);
    case SXML_DATUM_KIND_FLOAT:
        return sxml_binary_write_float(&encoder->body, datum.datum_details.float_number);
    case SXML_DATUM_KIND_DOUBLE:
        return sxml_binary_write_double(&encoder->body, datum.datum_details.double_number);
    case SXML_DATUM_KIND_STRING:
        return sxml_binary_write_view(&encoder->body, datum.datum_details.string.utf8);
    case SXML_DATUM_KIND_QNAME: {
        uint32_t name_id = 0;
        uint32_t prefix_id = 0;
        status = sxml_program_encoder_intern_name(encoder, datum.datum_details.qname.expanded_name,
                                                  &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_prefix(
                encoder, datum.datum_details.qname.namespace_prefix, &prefix_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, prefix_id);
        }
        return status;
    }
    case SXML_DATUM_KIND_DATE_TIME: {
        const sxml_date_time date_time = datum.datum_details.date_time;
        status = sxml_binary_write_varsint(&encoder->body, date_time.year);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, date_time.month);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, date_time.day);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, date_time.hour);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, date_time.minute);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, date_time.second);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint32(&encoder->body, date_time.nanosecond);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, date_time.has_timezone ? 1U : 0U);
        }
        if (status == SXML_STATUS_OK && date_time.has_timezone) {
            status = sxml_binary_write_varsint(&encoder->body, date_time.timezone_offset_minutes);
        }
        return status;
    }
    case SXML_DATUM_KIND_DURATION: {
        const sxml_duration duration = datum.datum_details.duration;
        status = sxml_binary_write_varsint(&encoder->body, duration.months);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varsint(&encoder->body, duration.seconds);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varsint(&encoder->body, duration.nanoseconds);
        }
        return status;
    }
    case SXML_DATUM_KIND_BINARY:
        return sxml_binary_write_view(&encoder->body, datum.datum_details.binary);
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status encode_xdm_work(sxml_program_encoder *encoder, xdm_encode_stack *stack) {
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && stack->frame_count > 0) {
        stack->frame_count -= 1U;
        const xdm_encode_frame frame = stack->frames[stack->frame_count];
        if (frame.kind == SXML_XDM_ENCODE_FRAME_SEQUENCE) {
            const sxml_sequence_representation representation =
                sxml_sequence_get_representation(frame.sequence);
            if (representation == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
                status = sxml_binary_write_uint8(&encoder->body, (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_EMPTY);
                continue;
            }
            if (representation == SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
                status = sxml_binary_write_uint8(&encoder->body,
                                                 (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_SINGLE_ITEM);
                if (status == SXML_STATUS_OK) {
                    status = push_encode_frame(
                        encoder->allocator, stack,
                        (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_ITEM,
                                           .item = frame.sequence.content});
                }
                continue;
            }
            if (representation == SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE ||
                representation == SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE) {
                sxml_integer_range range = {.first_integer = 0, .last_integer = 0};
                if (!sxml_sequence_read_integer_range(frame.sequence, &range)) {
                    status = SXML_STATUS_INVALID_ARGUMENT;
                    break;
                }
                const uint8_t tag =
                    representation == SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE
                        ? (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_INTEGER_RANGE
                        : (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_DESCENDING_INTEGER_RANGE;
                status = sxml_binary_write_uint8(&encoder->body, tag);
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_varsint(&encoder->body, range.first_integer);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_varsint(&encoder->body, range.last_integer);
                }
                continue;
            }
            uint64_t item_count = 0;
            status = sxml_sequence_count(frame.sequence, NULL, &item_count);
            if (status == SXML_STATUS_OK && item_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
                status = SXML_STATUS_LIMIT_EXCEEDED;
            }
            if (status == SXML_STATUS_OK) {
                status =
                    sxml_binary_write_uint8(&encoder->body, (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_ITEM_LIST);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, item_count);
            }
            /* Push items in reverse order so they pop in sequence order. */
            for (uint64_t reverse_offset = 0;
                 status == SXML_STATUS_OK && reverse_offset < item_count; reverse_offset += 1U) {
                const uint64_t item_index = item_count - 1U - reverse_offset;
                sxml_item item = {.representation = 0};
                status = sxml_sequence_get_item(
                    frame.sequence,
                    (sxml_item_request){.item_index = item_index, .error_record = NULL}, &item);
                if (status == SXML_STATUS_OK) {
                    status = push_encode_frame(
                        encoder->allocator, stack,
                        (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_ITEM, .item = item});
                }
            }
            continue;
        }

        const sxml_item item = frame.item;
        switch (sxml_item_get_kind(item)) {
        case SXML_ITEM_KIND_ATOMIC:
            status = encode_atomic_item(encoder, item);
            break;
        case SXML_ITEM_KIND_MAP: {
            const sxml_type_identifier type_annotation = sxml_item_get_type_annotation(item);
            if (type_annotation.index != SXML_TYPE_MAP &&
                type_annotation.index != SXML_TYPE_NONE) {
                /* Record: serialize type + field values in field order. */
                uint32_t type_id = 0;
                size_t field_count = 0;
                status = sxml_program_encoder_intern_type(encoder, type_annotation, &type_id);
                if (status == SXML_STATUS_OK) {
                    status = sxml_map_get_size(item, &field_count);
                }
                if (status == SXML_STATUS_OK) {
                    status =
                        sxml_binary_write_uint8(&encoder->body, (uint8_t)SXML_PROGRAM_ITEM_TAG_RECORD);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_varuint(&encoder->body, type_id);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_varuint(&encoder->body, field_count);
                }
                for (size_t reverse_offset = 0;
                     status == SXML_STATUS_OK && reverse_offset < field_count;
                     reverse_offset += 1U) {
                    const size_t field_index = field_count - 1U - reverse_offset;
                    sxml_sequence field_value = sxml_sequence_empty();
                    status = sxml_record_get_field_value(item, field_index, &field_value);
                    if (status == SXML_STATUS_OK) {
                        status = push_encode_frame(
                            encoder->allocator, stack,
                            (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_SEQUENCE,
                                               .sequence = field_value});
                    }
                }
            } else {
                size_t entry_count = 0;
                status = sxml_map_get_size(item, &entry_count);
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_uint8(&encoder->body, (uint8_t)SXML_PROGRAM_ITEM_TAG_MAP);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_varuint(&encoder->body, entry_count);
                }
                /* Push value then key for each entry in reverse order. */
                for (size_t reverse_offset = 0;
                     status == SXML_STATUS_OK && reverse_offset < entry_count;
                     reverse_offset += 1U) {
                    const size_t entry_index = entry_count - 1U - reverse_offset;
                    sxml_map_entry entry;
                    memset(&entry, 0, sizeof(entry));
                    status = sxml_map_get_entry(item, entry_index, &entry);
                    if (status == SXML_STATUS_OK) {
                        status = push_encode_frame(
                            encoder->allocator, stack,
                            (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_SEQUENCE,
                                               .sequence = entry.value});
                    }
                    if (status == SXML_STATUS_OK) {
                        status = push_encode_frame(
                            encoder->allocator, stack,
                            (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_ITEM, .item = entry.key});
                    }
                }
            }
            break;
        }
        case SXML_ITEM_KIND_ARRAY: {
            size_t member_count = 0;
            status = sxml_array_get_size(item, &member_count);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_uint8(&encoder->body, (uint8_t)SXML_PROGRAM_ITEM_TAG_ARRAY);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, member_count);
            }
            for (size_t reverse_offset = 0;
                 status == SXML_STATUS_OK && reverse_offset < member_count; reverse_offset += 1U) {
                const size_t member_index = member_count - 1U - reverse_offset;
                sxml_sequence member = sxml_sequence_empty();
                status = sxml_array_get_member(item, member_index, &member);
                if (status == SXML_STATUS_OK) {
                    status = push_encode_frame(
                        encoder->allocator, stack,
                        (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_SEQUENCE, .sequence = member});
                }
            }
            break;
        }
        case SXML_ITEM_KIND_FUNCTION: {
            sxml_function_item_description description;
            memset(&description, 0, sizeof(description));
            status = sxml_function_item_describe(item, &description);
            if (status == SXML_STATUS_OK &&
                (description.body.operations != &sxml_native_function_body_operations ||
                 description.function_annotations.function_annotation_count > 0 ||
                 description.captured_values.sequence_count > 0)) {
                status = SXML_STATUS_UNSUPPORTED_FEATURE;
            }
            uint32_t name_id = 0;
            uint32_t signature_id = 0;
            uint32_t symbol_id = 0;
            if (status == SXML_STATUS_OK) {
                status =
                    sxml_program_encoder_intern_name(encoder, description.function_name, &name_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_program_encoder_intern_type(encoder, description.signature,
                                                          &signature_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_program_encoder_intern_native(
                    encoder, (const sxml_native_function *)description.body.state, &symbol_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_uint8(&encoder->body,
                                                 (uint8_t)SXML_PROGRAM_ITEM_TAG_NATIVE_FUNCTION);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, name_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, signature_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, symbol_id);
            }
            break;
        }
        case SXML_ITEM_KIND_NODE:
        case SXML_ITEM_KIND_JSON_NODE:
            status = SXML_STATUS_UNSUPPORTED_FEATURE;
            break;
        }
    }
    return status;
}

sxml_status sxml_program_encode_sequence(sxml_program_encoder *encoder, sxml_sequence sequence) {
    xdm_encode_stack stack = {.frames = NULL, .frame_count = 0, .frame_capacity = 0};
    sxml_status status = push_encode_frame(
        encoder->allocator, &stack,
        (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_SEQUENCE, .sequence = sequence});
    if (status == SXML_STATUS_OK) {
        status = encode_xdm_work(encoder, &stack);
    }
    sxml_allocator_release(encoder->allocator, stack.frames);
    return status;
}

sxml_status sxml_program_encode_item(sxml_program_encoder *encoder, sxml_item item) {
    xdm_encode_stack stack = {.frames = NULL, .frame_count = 0, .frame_capacity = 0};
    sxml_status status =
        push_encode_frame(encoder->allocator, &stack,
                          (xdm_encode_frame){.kind = SXML_XDM_ENCODE_FRAME_ITEM, .item = item});
    if (status == SXML_STATUS_OK) {
        status = encode_xdm_work(encoder, &stack);
    }
    sxml_allocator_release(encoder->allocator, stack.frames);
    return status;
}

/* Iterative XDM decoder (zero C recursion, D71). */

typedef enum xdm_decode_frame_kind {
    SXML_XDM_DECODE_FRAME_SEQUENCE_SINGLE,
    SXML_XDM_DECODE_FRAME_SEQUENCE_LIST,
    SXML_XDM_DECODE_FRAME_MAP,
    SXML_XDM_DECODE_FRAME_RECORD,
    SXML_XDM_DECODE_FRAME_ARRAY,
} xdm_decode_frame_kind;

typedef struct xdm_decode_frame {
    xdm_decode_frame_kind kind;
    size_t expected_count;
    size_t filled_count;
    bool expects_map_value;
    sxml_type_identifier record_type;
    sxml_item *items;
    sxml_map_entry *map_entries;
    sxml_sequence *sequences;
} xdm_decode_frame;

typedef struct xdm_decode_stack {
    xdm_decode_frame *frames;
    size_t frame_count;
    size_t frame_capacity;
} xdm_decode_stack;

static void release_decode_frame(sxml_allocator allocator, xdm_decode_frame *frame) {
    if (frame->items != NULL) {
        for (size_t item_index = 0; item_index < frame->filled_count; item_index += 1U) {
            sxml_item_release(frame->items[item_index]);
        }
        sxml_allocator_release(allocator, frame->items);
    }
    if (frame->map_entries != NULL) {
        for (size_t entry_index = 0; entry_index < frame->filled_count; entry_index += 1U) {
            sxml_item_release(frame->map_entries[entry_index].key);
            sxml_sequence_release(frame->map_entries[entry_index].value);
        }
        if (frame->expects_map_value) {
            sxml_item_release(frame->map_entries[frame->filled_count].key);
        }
        sxml_allocator_release(allocator, frame->map_entries);
    }
    if (frame->sequences != NULL) {
        for (size_t seq_index = 0; seq_index < frame->filled_count; seq_index += 1U) {
            sxml_sequence_release(frame->sequences[seq_index]);
        }
        sxml_allocator_release(allocator, frame->sequences);
    }
}

static sxml_status push_decode_frame(sxml_allocator allocator, xdm_decode_stack *stack,
                                     xdm_decode_frame frame) {
    if (stack->frame_count >= SXML_PROGRAM_MAX_NESTING_DEPTH) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (stack->frame_count == stack->frame_capacity) {
        const size_t next_capacity = stack->frame_capacity == 0 ? 16U : stack->frame_capacity * 2U;
        void *memory = NULL;
        const sxml_status status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = next_capacity * sizeof(xdm_decode_frame),
                                      .alignment = alignof(xdm_decode_frame)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (stack->frame_count > 0) {
            memcpy(memory, stack->frames, stack->frame_count * sizeof(xdm_decode_frame));
        }
        sxml_allocator_release(allocator, stack->frames);
        stack->frames = (xdm_decode_frame *)memory;
        stack->frame_capacity = next_capacity;
    }
    stack->frames[stack->frame_count] = frame;
    stack->frame_count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status decode_atomic_item(sxml_program_decoder *decoder, sxml_item *item) {
    uint32_t type_id = 0;
    uint8_t datum_kind_byte = 0;
    sxml_type_identifier type = {.index = SXML_TYPE_NONE};
    sxml_status status = read_uint32_var(&decoder->reader, &type_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_program_decoder_resolve_type(decoder, type_id, &type);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &datum_kind_byte);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (datum_kind_byte > (uint8_t)SXML_DATUM_KIND_BINARY) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    sxml_atomic_datum datum;
    memset(&datum, 0, sizeof(datum));
    datum.datum_kind = (sxml_datum_kind)datum_kind_byte;
    switch (datum.datum_kind) {
    case SXML_DATUM_KIND_BOOLEAN: {
        uint8_t boolean_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &boolean_byte);
        datum.datum_details.boolean = boolean_byte != 0;
        break;
    }
    case SXML_DATUM_KIND_INTEGER:
        status = sxml_binary_read_varsint(&decoder->reader, &datum.datum_details.integer);
        break;
    case SXML_DATUM_KIND_DECIMAL:
        status = sxml_binary_read_view(&decoder->reader, &datum.datum_details.decimal_text);
        break;
    case SXML_DATUM_KIND_FLOAT:
        status = sxml_binary_read_float(&decoder->reader, &datum.datum_details.float_number);
        break;
    case SXML_DATUM_KIND_DOUBLE:
        status = sxml_binary_read_double(&decoder->reader, &datum.datum_details.double_number);
        break;
    case SXML_DATUM_KIND_STRING: {
        sxml_byte_view utf8 = {.bytes = NULL, .byte_count = 0};
        status = sxml_binary_read_view(&decoder->reader, &utf8);
        if (status == SXML_STATUS_OK) {
            status = sxml_string_from_utf8(utf8, &datum.datum_details.string);
            if (status == SXML_STATUS_INVALID_UTF8) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
        }
        break;
    }
    case SXML_DATUM_KIND_QNAME: {
        uint32_t name_id = 0;
        uint32_t prefix_id = 0;
        status = read_uint32_var(&decoder->reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &prefix_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(decoder, name_id,
                                                       &datum.datum_details.qname.expanded_name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_prefix(
                decoder, prefix_id, &datum.datum_details.qname.namespace_prefix);
        }
        break;
    }
    case SXML_DATUM_KIND_DATE_TIME: {
        sxml_date_time *date_time = &datum.datum_details.date_time;
        uint8_t has_timezone_byte = 0;
        int64_t offset_minutes = 0;
        status = sxml_binary_read_varsint(&decoder->reader, &date_time->year);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &date_time->month);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &date_time->day);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &date_time->hour);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &date_time->minute);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &date_time->second);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint32(&decoder->reader, &date_time->nanosecond);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &has_timezone_byte);
        }
        date_time->has_timezone = has_timezone_byte != 0;
        if (status == SXML_STATUS_OK && date_time->has_timezone) {
            status = sxml_binary_read_varsint(&decoder->reader, &offset_minutes);
            if (status == SXML_STATUS_OK &&
                (offset_minutes < -840 || offset_minutes > 840)) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            date_time->timezone_offset_minutes = (int16_t)offset_minutes;
        }
        break;
    }
    case SXML_DATUM_KIND_DURATION: {
        sxml_duration *duration = &datum.datum_details.duration;
        int64_t nanoseconds = 0;
        status = sxml_binary_read_varsint(&decoder->reader, &duration->months);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varsint(&decoder->reader, &duration->seconds);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varsint(&decoder->reader, &nanoseconds);
        }
        if (status == SXML_STATUS_OK &&
            (nanoseconds < -999999999 || nanoseconds > 999999999)) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        duration->nanoseconds = (int32_t)nanoseconds;
        break;
    }
    case SXML_DATUM_KIND_BINARY:
        status = sxml_binary_read_view(&decoder->reader, &datum.datum_details.binary);
        break;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = sxml_atomic_item_make(decoder->processor->item_heap,
                                   &(sxml_atomic_item_request){.type = type, .datum = datum}, item);
    if (status == SXML_STATUS_INVALID_ARGUMENT) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    return status;
}

typedef enum xdm_decode_target {
    SXML_XDM_DECODE_TARGET_SEQUENCE,
    SXML_XDM_DECODE_TARGET_ITEM,
} xdm_decode_target;

typedef struct xdm_decode_result {
    bool is_sequence;
    sxml_sequence sequence;
    sxml_item item;
} xdm_decode_result;

static sxml_status decode_xdm_value(sxml_program_decoder *decoder, xdm_decode_target target,
                                    xdm_decode_result *result) {
    xdm_decode_stack stack = {.frames = NULL, .frame_count = 0, .frame_capacity = 0};
    bool reading_sequence = target == SXML_XDM_DECODE_TARGET_SEQUENCE;
    bool has_value = false;
    bool value_is_sequence = false;
    sxml_sequence current_sequence = sxml_sequence_empty();
    sxml_item current_item = {.representation = 0};
    sxml_status status = SXML_STATUS_OK;

    while (status == SXML_STATUS_OK) {
        if (!has_value) {
            if (reading_sequence) {
                uint8_t tag = 0;
                status = sxml_binary_read_uint8(&decoder->reader, &tag);
                if (status != SXML_STATUS_OK) {
                    break;
                }
                if (tag == (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_EMPTY) {
                    current_sequence = sxml_sequence_empty();
                    value_is_sequence = true;
                    has_value = true;
                } else if (tag == (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_SINGLE_ITEM) {
                    status = push_decode_frame(
                        decoder->allocator, &stack,
                        (xdm_decode_frame){.kind = SXML_XDM_DECODE_FRAME_SEQUENCE_SINGLE});
                    reading_sequence = false;
                } else if (tag == (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_INTEGER_RANGE ||
                           tag == (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_DESCENDING_INTEGER_RANGE) {
                    sxml_integer_range range = {.first_integer = 0, .last_integer = 0};
                    status = sxml_binary_read_varsint(&decoder->reader, &range.first_integer);
                    if (status == SXML_STATUS_OK) {
                        status = sxml_binary_read_varsint(&decoder->reader, &range.last_integer);
                    }
                    if (status == SXML_STATUS_OK) {
                        status = tag == (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_INTEGER_RANGE
                                     ? sxml_sequence_make_integer_range(
                                           decoder->processor->item_heap, range, &current_sequence)
                                     : sxml_sequence_make_descending_integer_range(
                                           decoder->processor->item_heap, range, &current_sequence);
                    }
                    value_is_sequence = true;
                    has_value = true;
                } else if (tag == (uint8_t)SXML_PROGRAM_SEQUENCE_TAG_ITEM_LIST) {
                    uint64_t count = 0;
                    status = sxml_binary_read_varuint(&decoder->reader, &count);
                    if (status == SXML_STATUS_OK && count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
                        status = SXML_STATUS_MALFORMED_INPUT;
                    }
                    if (status == SXML_STATUS_OK && count == 0) {
                        current_sequence = sxml_sequence_empty();
                        value_is_sequence = true;
                        has_value = true;
                    } else if (status == SXML_STATUS_OK) {
                        void *memory = NULL;
                        status = sxml_allocator_allocate(
                            decoder->allocator,
                            (sxml_allocation_request){.byte_count = (size_t)count *
                                                                    sizeof(sxml_item),
                                                      .alignment = alignof(sxml_item)},
                            &memory);
                        if (status == SXML_STATUS_OK) {
                            status = push_decode_frame(
                                decoder->allocator, &stack,
                                (xdm_decode_frame){.kind = SXML_XDM_DECODE_FRAME_SEQUENCE_LIST,
                                                   .expected_count = (size_t)count,
                                                   .items = (sxml_item *)memory});
                            if (status != SXML_STATUS_OK) {
                                sxml_allocator_release(decoder->allocator, memory);
                            }
                        }
                        reading_sequence = false;
                    }
                } else {
                    status = SXML_STATUS_MALFORMED_INPUT;
                }
            } else {
                uint8_t tag = 0;
                status = sxml_binary_read_uint8(&decoder->reader, &tag);
                if (status != SXML_STATUS_OK) {
                    break;
                }
                if (tag == (uint8_t)SXML_PROGRAM_ITEM_TAG_ATOMIC) {
                    status = decode_atomic_item(decoder, &current_item);
                    value_is_sequence = false;
                    has_value = true;
                } else if (tag == (uint8_t)SXML_PROGRAM_ITEM_TAG_NATIVE_FUNCTION) {
                    uint32_t name_id = 0;
                    uint32_t signature_id = 0;
                    uint32_t symbol_id = 0;
                    sxml_name_identifier function_name = {.index = 0};
                    sxml_type_identifier signature = {.index = SXML_TYPE_NONE};
                    const sxml_native_function *native_function = NULL;
                    status = read_uint32_var(&decoder->reader, &name_id);
                    if (status == SXML_STATUS_OK) {
                        status = read_uint32_var(&decoder->reader, &signature_id);
                    }
                    if (status == SXML_STATUS_OK) {
                        status = read_uint32_var(&decoder->reader, &symbol_id);
                    }
                    if (status == SXML_STATUS_OK) {
                        status = sxml_program_decoder_resolve_name(decoder, name_id, &function_name);
                    }
                    if (status == SXML_STATUS_OK) {
                        status = sxml_program_decoder_resolve_type(decoder, signature_id, &signature);
                    }
                    if (status == SXML_STATUS_OK) {
                        status = sxml_program_decoder_resolve_native(decoder, symbol_id,
                                                                     &native_function);
                    }
                    if (status == SXML_STATUS_OK && native_function == NULL) {
                        status = SXML_STATUS_MALFORMED_INPUT;
                    }
                    if (status == SXML_STATUS_OK) {
                        status = sxml_function_item_make(
                            decoder->processor->item_heap,
                            &(sxml_function_item_request){
                                .function_name = function_name,
                                .signature = signature,
                                .body = {.state = (void *)native_function,
                                         .operations = &sxml_native_function_body_operations}},
                            &current_item);
                        if (status == SXML_STATUS_INVALID_ARGUMENT) {
                            status = SXML_STATUS_MALFORMED_INPUT;
                        }
                    }
                    value_is_sequence = false;
                    has_value = true;
                } else if (tag == (uint8_t)SXML_PROGRAM_ITEM_TAG_MAP) {
                    uint64_t entry_count = 0;
                    status = sxml_binary_read_varuint(&decoder->reader, &entry_count);
                    if (status == SXML_STATUS_OK && entry_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
                        status = SXML_STATUS_MALFORMED_INPUT;
                    }
                    if (status == SXML_STATUS_OK && entry_count == 0) {
                        status = sxml_map_make(
                            decoder->processor->item_heap,
                            &(sxml_map_request){
                                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_REJECT},
                            &current_item);
                        value_is_sequence = false;
                        has_value = true;
                    } else if (status == SXML_STATUS_OK) {
                        void *memory = NULL;
                        status = sxml_allocator_allocate(
                            decoder->allocator,
                            (sxml_allocation_request){.byte_count = (size_t)entry_count *
                                                                    sizeof(sxml_map_entry),
                                                      .alignment = alignof(sxml_map_entry)},
                            &memory);
                        if (status == SXML_STATUS_OK) {
                            status = push_decode_frame(
                                decoder->allocator, &stack,
                                (xdm_decode_frame){.kind = SXML_XDM_DECODE_FRAME_MAP,
                                                   .expected_count = (size_t)entry_count,
                                                   .map_entries = (sxml_map_entry *)memory});
                            if (status != SXML_STATUS_OK) {
                                sxml_allocator_release(decoder->allocator, memory);
                            }
                        }
                        reading_sequence = false;
                    }
                } else if (tag == (uint8_t)SXML_PROGRAM_ITEM_TAG_RECORD) {
                    uint32_t type_id = 0;
                    uint64_t field_count = 0;
                    sxml_type_identifier record_type = {.index = SXML_TYPE_NONE};
                    status = read_uint32_var(&decoder->reader, &type_id);
                    if (status == SXML_STATUS_OK) {
                        status = sxml_program_decoder_resolve_type(decoder, type_id, &record_type);
                    }
                    if (status == SXML_STATUS_OK) {
                        status = sxml_binary_read_varuint(&decoder->reader, &field_count);
                    }
                    if (status == SXML_STATUS_OK && field_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
                        status = SXML_STATUS_MALFORMED_INPUT;
                    }
                    if (status == SXML_STATUS_OK && field_count == 0) {
                        status = sxml_record_make(
                            decoder->processor->item_heap,
                            &(sxml_record_request){.record_type = record_type}, &current_item);
                        if (status == SXML_STATUS_INVALID_ARGUMENT) {
                            status = SXML_STATUS_MALFORMED_INPUT;
                        }
                        value_is_sequence = false;
                        has_value = true;
                    } else if (status == SXML_STATUS_OK) {
                        void *memory = NULL;
                        status = sxml_allocator_allocate(
                            decoder->allocator,
                            (sxml_allocation_request){.byte_count = (size_t)field_count *
                                                                    sizeof(sxml_sequence),
                                                      .alignment = alignof(sxml_sequence)},
                            &memory);
                        if (status == SXML_STATUS_OK) {
                            status = push_decode_frame(
                                decoder->allocator, &stack,
                                (xdm_decode_frame){.kind = SXML_XDM_DECODE_FRAME_RECORD,
                                                   .expected_count = (size_t)field_count,
                                                   .record_type = record_type,
                                                   .sequences = (sxml_sequence *)memory});
                            if (status != SXML_STATUS_OK) {
                                sxml_allocator_release(decoder->allocator, memory);
                            }
                        }
                        reading_sequence = true;
                    }
                } else if (tag == (uint8_t)SXML_PROGRAM_ITEM_TAG_ARRAY) {
                    uint64_t member_count = 0;
                    status = sxml_binary_read_varuint(&decoder->reader, &member_count);
                    if (status == SXML_STATUS_OK && member_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
                        status = SXML_STATUS_MALFORMED_INPUT;
                    }
                    if (status == SXML_STATUS_OK && member_count == 0) {
                        status = sxml_array_make(decoder->processor->item_heap,
                                                 (sxml_sequence_view){.sequences = NULL,
                                                                      .sequence_count = 0},
                                                 &current_item);
                        value_is_sequence = false;
                        has_value = true;
                    } else if (status == SXML_STATUS_OK) {
                        void *memory = NULL;
                        status = sxml_allocator_allocate(
                            decoder->allocator,
                            (sxml_allocation_request){.byte_count = (size_t)member_count *
                                                                    sizeof(sxml_sequence),
                                                      .alignment = alignof(sxml_sequence)},
                            &memory);
                        if (status == SXML_STATUS_OK) {
                            status = push_decode_frame(
                                decoder->allocator, &stack,
                                (xdm_decode_frame){.kind = SXML_XDM_DECODE_FRAME_ARRAY,
                                                   .expected_count = (size_t)member_count,
                                                   .sequences = (sxml_sequence *)memory});
                            if (status != SXML_STATUS_OK) {
                                sxml_allocator_release(decoder->allocator, memory);
                            }
                        }
                        reading_sequence = true;
                    }
                } else {
                    status = SXML_STATUS_MALFORMED_INPUT;
                }
            }
            continue;
        }

        /* Deliver current_sequence / current_item to the parent frame, or finish. */
        if (stack.frame_count == 0) {
            result->is_sequence = value_is_sequence;
            result->sequence = current_sequence;
            result->item = current_item;
            sxml_allocator_release(decoder->allocator, stack.frames);
            return SXML_STATUS_OK;
        }

        xdm_decode_frame *parent = &stack.frames[stack.frame_count - 1U];
        switch (parent->kind) {
        case SXML_XDM_DECODE_FRAME_SEQUENCE_SINGLE:
            current_sequence = sxml_sequence_from_item(current_item);
            value_is_sequence = true;
            stack.frame_count -= 1U;
            break;
        case SXML_XDM_DECODE_FRAME_SEQUENCE_LIST:
            parent->items[parent->filled_count] = current_item;
            parent->filled_count += 1U;
            if (parent->filled_count == parent->expected_count) {
                status = sxml_sequence_make_vector(
                    decoder->processor->item_heap,
                    (sxml_item_view){.items = parent->items, .item_count = parent->filled_count},
                    &current_sequence);
                release_decode_frame(decoder->allocator, parent);
                stack.frame_count -= 1U;
                value_is_sequence = true;
            } else {
                has_value = false;
                reading_sequence = false;
            }
            break;
        case SXML_XDM_DECODE_FRAME_MAP:
            if (!parent->expects_map_value) {
                parent->map_entries[parent->filled_count].key = current_item;
                parent->expects_map_value = true;
                has_value = false;
                reading_sequence = true;
            } else {
                parent->map_entries[parent->filled_count].value = current_sequence;
                parent->expects_map_value = false;
                parent->filled_count += 1U;
                if (parent->filled_count == parent->expected_count) {
                    status = sxml_map_make(
                        decoder->processor->item_heap,
                        &(sxml_map_request){
                            .map_entries = {.map_entries = parent->map_entries,
                                            .map_entry_count = parent->filled_count},
                            .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_REJECT},
                        &current_item);
                    if (status == SXML_STATUS_INVALID_ARGUMENT ||
                        status == SXML_STATUS_DYNAMIC_ERROR) {
                        status = SXML_STATUS_MALFORMED_INPUT;
                    }
                    release_decode_frame(decoder->allocator, parent);
                    stack.frame_count -= 1U;
                    value_is_sequence = false;
                } else {
                    has_value = false;
                    reading_sequence = false;
                }
            }
            break;
        case SXML_XDM_DECODE_FRAME_RECORD:
            parent->sequences[parent->filled_count] = current_sequence;
            parent->filled_count += 1U;
            if (parent->filled_count == parent->expected_count) {
                status = sxml_record_make(
                    decoder->processor->item_heap,
                    &(sxml_record_request){
                        .record_type = parent->record_type,
                        .field_values = {.sequences = parent->sequences,
                                         .sequence_count = parent->filled_count}},
                    &current_item);
                if (status == SXML_STATUS_INVALID_ARGUMENT) {
                    status = SXML_STATUS_MALFORMED_INPUT;
                }
                release_decode_frame(decoder->allocator, parent);
                stack.frame_count -= 1U;
                value_is_sequence = false;
            } else {
                has_value = false;
                reading_sequence = true;
            }
            break;
        case SXML_XDM_DECODE_FRAME_ARRAY:
            parent->sequences[parent->filled_count] = current_sequence;
            parent->filled_count += 1U;
            if (parent->filled_count == parent->expected_count) {
                status = sxml_array_make(
                    decoder->processor->item_heap,
                    (sxml_sequence_view){.sequences = parent->sequences,
                                         .sequence_count = parent->filled_count},
                    &current_item);
                release_decode_frame(decoder->allocator, parent);
                stack.frame_count -= 1U;
                value_is_sequence = false;
            } else {
                has_value = false;
                reading_sequence = true;
            }
            break;
        }
    }

    if (has_value) {
        if (value_is_sequence) {
            sxml_sequence_release(current_sequence);
        } else {
            sxml_item_release(current_item);
        }
    }
    for (size_t frame_index = 0; frame_index < stack.frame_count; frame_index += 1U) {
        release_decode_frame(decoder->allocator, &stack.frames[frame_index]);
    }
    sxml_allocator_release(decoder->allocator, stack.frames);
    return status;
}

sxml_status sxml_program_decode_sequence(sxml_program_decoder *decoder, sxml_sequence *sequence) {
    xdm_decode_result result;
    memset(&result, 0, sizeof(result));
    const sxml_status status = decode_xdm_value(decoder, SXML_XDM_DECODE_TARGET_SEQUENCE, &result);
    if (status == SXML_STATUS_OK) {
        *sequence = result.sequence;
    }
    return status;
}

sxml_status sxml_program_decode_item(sxml_program_decoder *decoder, sxml_item *item) {
    xdm_decode_result result;
    memset(&result, 0, sizeof(result));
    const sxml_status status = decode_xdm_value(decoder, SXML_XDM_DECODE_TARGET_ITEM, &result);
    if (status == SXML_STATUS_OK) {
        *item = result.item;
    }
    return status;
}

/* ------------------------------------ Serialization parameters codec */

static sxml_status encode_element_name_view(sxml_program_encoder *encoder,
                                            sxml_element_name_view view) {
    sxml_status status = sxml_binary_write_varuint(&encoder->body, view.element_name_count);
    for (size_t name_index = 0; status == SXML_STATUS_OK && name_index < view.element_name_count;
         name_index += 1U) {
        uint32_t name_id = 0;
        status =
            sxml_program_encoder_intern_name(encoder, view.element_names[name_index], &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
    }
    return status;
}

static sxml_status decode_element_name_view(sxml_program_decoder *decoder,
                                            sxml_name_identifier **storage,
                                            sxml_element_name_view *view) {
    *storage = NULL;
    *view = (sxml_element_name_view){.element_names = NULL, .element_name_count = 0};
    uint64_t count = 0;
    sxml_status status = sxml_binary_read_varuint(&decoder->reader, &count);
    if (status != SXML_STATUS_OK || count == 0) {
        return status;
    }
    if (count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    void *memory = NULL;
    status = sxml_allocator_allocate(
        decoder->allocator,
        (sxml_allocation_request){.byte_count = (size_t)count * sizeof(sxml_name_identifier),
                                  .alignment = alignof(sxml_name_identifier)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_name_identifier *names = (sxml_name_identifier *)memory;
    for (size_t name_index = 0; status == SXML_STATUS_OK && name_index < (size_t)count;
         name_index += 1U) {
        uint32_t name_id = 0;
        status = read_uint32_var(&decoder->reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(decoder, name_id, &names[name_index]);
        }
        if (status == SXML_STATUS_OK && names[name_index].index == 0) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(decoder->allocator, names);
        return status;
    }
    *storage = names;
    *view = (sxml_element_name_view){.element_names = names, .element_name_count = (size_t)count};
    return SXML_STATUS_OK;
}

sxml_status sxml_program_encode_serialization_parameters(
    sxml_program_encoder *encoder, const sxml_serialization_parameters *parameters) {
    if (parameters == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (parameters->exi_parameters != NULL &&
        (parameters->exi_parameters->schema != NULL ||
         parameters->exi_parameters->schema_resolver.operations != NULL)) {
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    const uint8_t enum_bytes[18] = {
        (uint8_t)parameters->serialization_method,
        (uint8_t)parameters->allow_duplicate_names,
        (uint8_t)parameters->byte_order_mark,
        (uint8_t)parameters->canonical,
        (uint8_t)parameters->csv_header,
        (uint8_t)parameters->character_encoding,
        (uint8_t)parameters->escape_solidus,
        (uint8_t)parameters->escape_uri_attributes,
        (uint8_t)parameters->include_content_type,
        (uint8_t)parameters->indent,
        (uint8_t)parameters->indent_attributes,
        (uint8_t)parameters->json_lines,
        (uint8_t)parameters->json_node_output_method,
        (uint8_t)parameters->line_ending,
        (uint8_t)parameters->normalization_form,
        (uint8_t)parameters->omit_xml_declaration,
        (uint8_t)parameters->standalone,
        (uint8_t)parameters->undeclare_prefixes,
    };
    sxml_status status = sxml_binary_write_bytes(
        &encoder->body, (sxml_byte_view){.bytes = enum_bytes, .byte_count = sizeof(enum_bytes)});
    if (status == SXML_STATUS_OK) {
        status =
            sxml_binary_write_varuint(&encoder->body, parameters->csv_quote_character_codepoint);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, parameters->csv_separator_codepoint);
    }
    const uint8_t presence_mask =
        (uint8_t)((parameters->has_doctype_public ? 1U : 0U) |
                  (parameters->has_doctype_system ? 2U : 0U) |
                  (parameters->has_html_version ? 4U : 0U) |
                  (parameters->has_indent_unit ? 8U : 0U) |
                  (parameters->has_item_separator ? 16U : 0U) |
                  (parameters->has_media_type ? 32U : 0U) |
                  (parameters->has_version ? 64U : 0U) |
                  (parameters->exi_parameters != NULL ? 128U : 0U));
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, presence_mask);
    }
    if (status == SXML_STATUS_OK && parameters->has_doctype_public) {
        status = sxml_binary_write_view(&encoder->body, parameters->doctype_public);
    }
    if (status == SXML_STATUS_OK && parameters->has_doctype_system) {
        status = sxml_binary_write_view(&encoder->body, parameters->doctype_system);
    }
    if (status == SXML_STATUS_OK && parameters->has_html_version) {
        status = sxml_binary_write_view(&encoder->body, parameters->html_version);
    }
    if (status == SXML_STATUS_OK && parameters->has_indent_unit) {
        status = sxml_binary_write_view(&encoder->body, parameters->indent_unit);
    }
    if (status == SXML_STATUS_OK && parameters->has_item_separator) {
        status = sxml_binary_write_view(&encoder->body, parameters->item_separator);
    }
    if (status == SXML_STATUS_OK && parameters->has_media_type) {
        status = sxml_binary_write_view(&encoder->body, parameters->media_type);
    }
    if (status == SXML_STATUS_OK && parameters->has_version) {
        status = sxml_binary_write_view(&encoder->body, parameters->version);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_element_name_view(encoder, parameters->cdata_section_elements);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_element_name_view(encoder, parameters->suppress_indentation);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(
            &encoder->body, parameters->use_character_maps.character_mapping_count);
    }
    for (size_t mapping_index = 0;
         status == SXML_STATUS_OK &&
         mapping_index < parameters->use_character_maps.character_mapping_count;
         mapping_index += 1U) {
        const sxml_character_mapping mapping =
            parameters->use_character_maps.character_mappings[mapping_index];
        status = sxml_binary_write_varuint(&encoder->body, mapping.codepoint);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, mapping.replacement_text);
        }
    }
    if (status == SXML_STATUS_OK && parameters->exi_parameters != NULL) {
        const sxml_exi_serialization_parameters *exi = parameters->exi_parameters;
        const uint16_t exi_flags =
            (uint16_t)((exi->options.fidelity.preserves_comments ? 1U : 0U) |
                       (exi->options.fidelity.preserves_processing_instructions ? 2U : 0U) |
                       (exi->options.fidelity.preserves_dtd ? 4U : 0U) |
                       (exi->options.fidelity.preserves_prefixes ? 8U : 0U) |
                       (exi->options.fidelity.preserves_lexical_values ? 16U : 0U) |
                       (exi->options.is_strict ? 32U : 0U) |
                       (exi->options.is_fragment ? 64U : 0U) |
                       (exi->options.allows_self_contained ? 128U : 0U) |
                       (exi->options.has_block_size ? 256U : 0U) |
                       (exi->options.has_value_max_length ? 512U : 0U) |
                       (exi->options.has_value_partition_capacity ? 1024U : 0U) |
                       (exi->header_options.includes_cookie ? 2048U : 0U) |
                       (exi->header_options.includes_options ? 4096U : 0U) |
                       (exi->header_options.includes_schema_identifier ? 8192U : 0U) |
                       (exi->canonicalization.is_canonical ? 16384U : 0U) |
                       (exi->canonicalization.omits_options_document ? 32768U : 0U));
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)exi->options.alignment);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint16(&encoder->body, exi_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body,
                                             exi->canonicalization.uses_utc_time ? 1U : 0U);
        }
        if (status == SXML_STATUS_OK && exi->options.has_block_size) {
            status = sxml_binary_write_varuint(&encoder->body, exi->options.block_size);
        }
        if (status == SXML_STATUS_OK && exi->options.has_value_max_length) {
            status = sxml_binary_write_varuint(&encoder->body, exi->options.value_max_length);
        }
        if (status == SXML_STATUS_OK && exi->options.has_value_partition_capacity) {
            status =
                sxml_binary_write_varuint(&encoder->body, exi->options.value_partition_capacity);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(
                &encoder->body, (uint8_t)exi->options.schema_identifier.schema_identifier_kind);
        }
        if (status == SXML_STATUS_OK &&
            exi->options.schema_identifier.schema_identifier_kind ==
                SXML_EXI_SCHEMA_IDENTIFIER_TEXT) {
            status = sxml_binary_write_view(&encoder->body, exi->options.schema_identifier.text);
        }
        const sxml_exi_datatype_representation_view drm = exi->options.datatype_representation_map;
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, drm.datatype_representation_count);
        }
        for (size_t entry_index = 0;
             status == SXML_STATUS_OK && entry_index < drm.datatype_representation_count;
             entry_index += 1U) {
            uint32_t schema_type_id = 0;
            uint32_t representation_id = 0;
            status = sxml_program_encoder_intern_name(
                encoder, drm.datatype_representations[entry_index].schema_type, &schema_type_id);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_encoder_intern_name(
                    encoder, drm.datatype_representations[entry_index].representation,
                    &representation_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, schema_type_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, representation_id);
            }
        }
        if (status == SXML_STATUS_OK) {
            status = encode_element_name_view(encoder, exi->self_contained_elements);
        }
    }
    return status;
}

static bool flag_is_valid(uint8_t value) {
    return value <= (uint8_t)SXML_SERIALIZATION_FLAG_YES;
}

sxml_status sxml_program_decode_serialization_parameters(
    sxml_program_decoder *decoder, sxml_serialization_parameter_reader *reader,
    sxml_serialization_parameters *parameters) {
    if (decoder == NULL || reader == NULL || parameters == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    uint8_t enum_bytes[18] = {0};
    sxml_status status = SXML_STATUS_OK;
    for (size_t byte_index = 0; status == SXML_STATUS_OK && byte_index < sizeof(enum_bytes);
         byte_index += 1U) {
        status = sxml_binary_read_uint8(&decoder->reader, &enum_bytes[byte_index]);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (enum_bytes[0] > (uint8_t)SXML_SERIALIZATION_METHOD_EXI || !flag_is_valid(enum_bytes[1]) ||
        !flag_is_valid(enum_bytes[2]) || !flag_is_valid(enum_bytes[3]) ||
        !flag_is_valid(enum_bytes[4]) ||
        enum_bytes[5] > (uint8_t)SXML_CHARACTER_ENCODING_ISO_8859_1 ||
        !flag_is_valid(enum_bytes[6]) || !flag_is_valid(enum_bytes[7]) ||
        !flag_is_valid(enum_bytes[8]) || !flag_is_valid(enum_bytes[9]) ||
        !flag_is_valid(enum_bytes[10]) || !flag_is_valid(enum_bytes[11]) ||
        enum_bytes[12] > (uint8_t)SXML_JSON_NODE_OUTPUT_METHOD_TEXT ||
        enum_bytes[13] > (uint8_t)SXML_LINE_ENDING_CARRIAGE_RETURN ||
        enum_bytes[14] > (uint8_t)SXML_NORMALIZATION_FORM_FULLY_NORMALIZED ||
        !flag_is_valid(enum_bytes[15]) || enum_bytes[16] > (uint8_t)SXML_STANDALONE_NO ||
        !flag_is_valid(enum_bytes[17])) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    sxml_serialization_parameters decoded;
    memset(&decoded, 0, sizeof(decoded));
    decoded.serialization_method = (sxml_serialization_method)enum_bytes[0];
    decoded.allow_duplicate_names = (sxml_serialization_flag)enum_bytes[1];
    decoded.byte_order_mark = (sxml_serialization_flag)enum_bytes[2];
    decoded.canonical = (sxml_serialization_flag)enum_bytes[3];
    decoded.csv_header = (sxml_serialization_flag)enum_bytes[4];
    decoded.character_encoding = (sxml_character_encoding)enum_bytes[5];
    decoded.escape_solidus = (sxml_serialization_flag)enum_bytes[6];
    decoded.escape_uri_attributes = (sxml_serialization_flag)enum_bytes[7];
    decoded.include_content_type = (sxml_serialization_flag)enum_bytes[8];
    decoded.indent = (sxml_serialization_flag)enum_bytes[9];
    decoded.indent_attributes = (sxml_serialization_flag)enum_bytes[10];
    decoded.json_lines = (sxml_serialization_flag)enum_bytes[11];
    decoded.json_node_output_method = (sxml_json_node_output_method)enum_bytes[12];
    decoded.line_ending = (sxml_line_ending)enum_bytes[13];
    decoded.normalization_form = (sxml_normalization_form)enum_bytes[14];
    decoded.omit_xml_declaration = (sxml_serialization_flag)enum_bytes[15];
    decoded.standalone = (sxml_standalone)enum_bytes[16];
    decoded.undeclare_prefixes = (sxml_serialization_flag)enum_bytes[17];

    status = read_uint32_var(&decoder->reader, &decoded.csv_quote_character_codepoint);
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(&decoder->reader, &decoded.csv_separator_codepoint);
    }
    uint8_t presence_mask = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &presence_mask);
    }
    decoded.has_doctype_public = (presence_mask & 1U) != 0;
    decoded.has_doctype_system = (presence_mask & 2U) != 0;
    decoded.has_html_version = (presence_mask & 4U) != 0;
    decoded.has_indent_unit = (presence_mask & 8U) != 0;
    decoded.has_item_separator = (presence_mask & 16U) != 0;
    decoded.has_media_type = (presence_mask & 32U) != 0;
    decoded.has_version = (presence_mask & 64U) != 0;
    const bool has_exi = (presence_mask & 128U) != 0;

    if (status == SXML_STATUS_OK && decoded.has_doctype_public) {
        status = sxml_binary_read_view(&decoder->reader, &decoded.doctype_public);
    }
    if (status == SXML_STATUS_OK && decoded.has_doctype_system) {
        status = sxml_binary_read_view(&decoder->reader, &decoded.doctype_system);
    }
    if (status == SXML_STATUS_OK && decoded.has_html_version) {
        status = sxml_binary_read_view(&decoder->reader, &decoded.html_version);
    }
    if (status == SXML_STATUS_OK && decoded.has_indent_unit) {
        status = sxml_binary_read_view(&decoder->reader, &decoded.indent_unit);
    }
    if (status == SXML_STATUS_OK && decoded.has_item_separator) {
        status = sxml_binary_read_view(&decoder->reader, &decoded.item_separator);
    }
    if (status == SXML_STATUS_OK && decoded.has_media_type) {
        status = sxml_binary_read_view(&decoder->reader, &decoded.media_type);
    }
    if (status == SXML_STATUS_OK && decoded.has_version) {
        status = sxml_binary_read_view(&decoder->reader, &decoded.version);
    }

    sxml_name_identifier *cdata_storage = NULL;
    sxml_name_identifier *suppress_storage = NULL;
    sxml_character_mapping *mappings_storage = NULL;
    sxml_exi_datatype_representation *drm_storage = NULL;
    sxml_name_identifier *exi_sc_storage = NULL;
    sxml_exi_serialization_parameters exi_decoded;
    memset(&exi_decoded, 0, sizeof(exi_decoded));

    if (status == SXML_STATUS_OK) {
        status = decode_element_name_view(decoder, &cdata_storage, &decoded.cdata_section_elements);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_element_name_view(decoder, &suppress_storage, &decoded.suppress_indentation);
    }
    if (status == SXML_STATUS_OK) {
        uint64_t mapping_count = 0;
        status = sxml_binary_read_varuint(&decoder->reader, &mapping_count);
        if (status == SXML_STATUS_OK && mapping_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK && mapping_count > 0) {
            void *memory = NULL;
            status = sxml_allocator_allocate(
                decoder->allocator,
                (sxml_allocation_request){.byte_count = (size_t)mapping_count *
                                                        sizeof(sxml_character_mapping),
                                          .alignment = alignof(sxml_character_mapping)},
                &memory);
            mappings_storage = (sxml_character_mapping *)memory;
            for (size_t mapping_index = 0;
                 status == SXML_STATUS_OK && mapping_index < (size_t)mapping_count;
                 mapping_index += 1U) {
                status = read_uint32_var(&decoder->reader,
                                         &mappings_storage[mapping_index].codepoint);
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_read_view(
                        &decoder->reader, &mappings_storage[mapping_index].replacement_text);
                }
            }
            if (status == SXML_STATUS_OK) {
                decoded.use_character_maps =
                    (sxml_character_map_view){.character_mappings = mappings_storage,
                                              .character_mapping_count = (size_t)mapping_count};
            }
        }
    }
    if (status == SXML_STATUS_OK && has_exi) {
        uint8_t alignment_byte = 0;
        uint16_t exi_flags = 0;
        uint8_t utc_byte = 0;
        uint8_t schema_id_kind_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &alignment_byte);
        if (status == SXML_STATUS_OK && alignment_byte > (uint8_t)SXML_EXI_ALIGNMENT_COMPRESSION) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint16(&decoder->reader, &exi_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &utc_byte);
        }
        exi_decoded.options.alignment = (sxml_exi_alignment)alignment_byte;
        exi_decoded.options.fidelity.preserves_comments = (exi_flags & 1U) != 0;
        exi_decoded.options.fidelity.preserves_processing_instructions = (exi_flags & 2U) != 0;
        exi_decoded.options.fidelity.preserves_dtd = (exi_flags & 4U) != 0;
        exi_decoded.options.fidelity.preserves_prefixes = (exi_flags & 8U) != 0;
        exi_decoded.options.fidelity.preserves_lexical_values = (exi_flags & 16U) != 0;
        exi_decoded.options.is_strict = (exi_flags & 32U) != 0;
        exi_decoded.options.is_fragment = (exi_flags & 64U) != 0;
        exi_decoded.options.allows_self_contained = (exi_flags & 128U) != 0;
        exi_decoded.options.has_block_size = (exi_flags & 256U) != 0;
        exi_decoded.options.has_value_max_length = (exi_flags & 512U) != 0;
        exi_decoded.options.has_value_partition_capacity = (exi_flags & 1024U) != 0;
        exi_decoded.header_options.includes_cookie = (exi_flags & 2048U) != 0;
        exi_decoded.header_options.includes_options = (exi_flags & 4096U) != 0;
        exi_decoded.header_options.includes_schema_identifier = (exi_flags & 8192U) != 0;
        exi_decoded.canonicalization.is_canonical = (exi_flags & 16384U) != 0;
        exi_decoded.canonicalization.omits_options_document = (exi_flags & 32768U) != 0;
        exi_decoded.canonicalization.uses_utc_time = utc_byte != 0;
        if (status == SXML_STATUS_OK && exi_decoded.options.has_block_size) {
            status = read_uint32_var(&decoder->reader, &exi_decoded.options.block_size);
        }
        if (status == SXML_STATUS_OK && exi_decoded.options.has_value_max_length) {
            status = read_uint32_var(&decoder->reader, &exi_decoded.options.value_max_length);
        }
        if (status == SXML_STATUS_OK && exi_decoded.options.has_value_partition_capacity) {
            status =
                read_uint32_var(&decoder->reader, &exi_decoded.options.value_partition_capacity);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &schema_id_kind_byte);
        }
        if (status == SXML_STATUS_OK &&
            schema_id_kind_byte > (uint8_t)SXML_EXI_SCHEMA_IDENTIFIER_TEXT) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        exi_decoded.options.schema_identifier.schema_identifier_kind =
            (sxml_exi_schema_identifier_kind)schema_id_kind_byte;
        if (status == SXML_STATUS_OK &&
            exi_decoded.options.schema_identifier.schema_identifier_kind ==
                SXML_EXI_SCHEMA_IDENTIFIER_TEXT) {
            status =
                sxml_binary_read_view(&decoder->reader, &exi_decoded.options.schema_identifier.text);
        }
        uint64_t drm_count = 0;
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varuint(&decoder->reader, &drm_count);
        }
        if (status == SXML_STATUS_OK && drm_count > SXML_PROGRAM_MAX_TABLE_ENTRIES) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK && drm_count > 0) {
            void *memory = NULL;
            status = sxml_allocator_allocate(
                decoder->allocator,
                (sxml_allocation_request){.byte_count = (size_t)drm_count *
                                                        sizeof(sxml_exi_datatype_representation),
                                          .alignment = alignof(sxml_exi_datatype_representation)},
                &memory);
            drm_storage = (sxml_exi_datatype_representation *)memory;
            for (size_t entry_index = 0;
                 status == SXML_STATUS_OK && entry_index < (size_t)drm_count; entry_index += 1U) {
                uint32_t schema_type_id = 0;
                uint32_t representation_id = 0;
                status = read_uint32_var(&decoder->reader, &schema_type_id);
                if (status == SXML_STATUS_OK) {
                    status = read_uint32_var(&decoder->reader, &representation_id);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_program_decoder_resolve_name(
                        decoder, schema_type_id, &drm_storage[entry_index].schema_type);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_program_decoder_resolve_name(
                        decoder, representation_id, &drm_storage[entry_index].representation);
                }
            }
            if (status == SXML_STATUS_OK) {
                exi_decoded.options.datatype_representation_map =
                    (sxml_exi_datatype_representation_view){.datatype_representations = drm_storage,
                                                            .datatype_representation_count =
                                                                (size_t)drm_count};
            }
        }
        if (status == SXML_STATUS_OK) {
            status = decode_element_name_view(decoder, &exi_sc_storage,
                                              &exi_decoded.self_contained_elements);
        }
        if (status == SXML_STATUS_OK) {
            decoded.exi_parameters = &exi_decoded;
        }
    }

    if (status == SXML_STATUS_OK) {
        /* Deep-copy decoded views and arrays into reader's arena. */
        status = sxml_serialization_parameter_reader_read_texts(
            reader, &(sxml_serialization_parameter_text_request){.base_parameters = &decoded},
            parameters);
    }

    sxml_allocator_release(decoder->allocator, cdata_storage);
    sxml_allocator_release(decoder->allocator, suppress_storage);
    sxml_allocator_release(decoder->allocator, mappings_storage);
    sxml_allocator_release(decoder->allocator, drm_storage);
    sxml_allocator_release(decoder->allocator, exi_sc_storage);
    return status;
}



