#include "program_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ir_pass_internal.h"
#include "processor_internal.h"
#include "register_plan_internal.h"
#include "sxml/name.h"
#include "sxml/types.h"

/*
 * IR unit codec for .sxmlc containers (code format 1; docs/BYTECODE.md,
 * Task 4). Encodes every semantic field of sxml_ir_unit and restores it
 * with post-relocation rule-bucket re-sorting, sxml_ir_verify, register
 * plan compilation, and sxml_ir_unit_seal.
 */

enum {
    SXML_PROGRAM_IR_MAX_ITEMS = 2000000U,
};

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

static sxml_status read_int32_var(sxml_binary_reader *reader, int32_t *value) {
    int64_t wide = 0;
    const sxml_status status = sxml_binary_read_varsint(reader, &wide);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (wide < INT32_MIN || wide > INT32_MAX) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *value = (int32_t)wide;
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Shared helpers */

static sxml_status encode_source_span(sxml_binary_writer *writer, sxml_ir_source_span span) {
    sxml_status status = sxml_binary_write_varuint(writer, span.byte_offset);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, span.byte_count);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, span.line_number);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, span.column_number);
    }
    return status;
}

static sxml_status decode_source_span(sxml_binary_reader *reader, sxml_ir_source_span *span) {
    sxml_status status = read_uint32_var(reader, &span->byte_offset);
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(reader, &span->byte_count);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(reader, &span->line_number);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(reader, &span->column_number);
    }
    return status;
}

static sxml_status encode_atom(sxml_binary_writer *writer, sxml_ir_atom atom) {
    sxml_status status = sxml_binary_write_uint8(writer, (uint8_t)atom.atom_kind);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (atom.atom_kind) {
    case SXML_IR_ATOM_KIND_NONE:
        return SXML_STATUS_OK;
    case SXML_IR_ATOM_KIND_CONSTANT:
        return sxml_binary_write_varuint(writer, atom.constant.value);
    case SXML_IR_ATOM_KIND_SLOT:
        return sxml_binary_write_varuint(writer, atom.slot.value);
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE:
        return sxml_binary_write_varuint(writer, atom.global_variable.value);
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status decode_atom(sxml_binary_reader *reader, sxml_ir_atom *atom) {
    uint8_t kind_byte = 0;
    sxml_status status = sxml_binary_read_uint8(reader, &kind_byte);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (kind_byte > (uint8_t)SXML_IR_ATOM_KIND_GLOBAL_VARIABLE) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    memset(atom, 0, sizeof(*atom));
    atom->atom_kind = (sxml_ir_atom_kind)kind_byte;
    switch (atom->atom_kind) {
    case SXML_IR_ATOM_KIND_NONE:
        return SXML_STATUS_OK;
    case SXML_IR_ATOM_KIND_CONSTANT:
        return read_uint32_var(reader, &atom->constant.value);
    case SXML_IR_ATOM_KIND_SLOT:
        return read_uint32_var(reader, &atom->slot.value);
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE:
        return read_uint32_var(reader, &atom->global_variable.value);
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

static sxml_status encode_focus(sxml_binary_writer *writer, sxml_ir_focus focus) {
    sxml_status status = sxml_binary_write_varuint(writer, focus.context_value.value);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, focus.context_position.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, focus.context_size.value);
    }
    return status;
}

static sxml_status decode_focus(sxml_binary_reader *reader, sxml_ir_focus *focus) {
    sxml_status status = read_uint32_var(reader, &focus->context_value.value);
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(reader, &focus->context_position.value);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(reader, &focus->context_size.value);
    }
    return status;
}

static sxml_status encode_sequence_type(sxml_program_encoder *encoder,
                                        sxml_sequence_type sequence_type) {
    uint32_t type_id = 0;
    sxml_status status = sxml_program_encoder_intern_type(encoder, sequence_type.item_type, &type_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, type_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)sequence_type.occurrence);
    }
    return status;
}

static sxml_status decode_sequence_type(sxml_program_decoder *decoder,
                                        sxml_sequence_type *sequence_type) {
    uint32_t type_id = 0;
    uint8_t occurrence_byte = 0;
    sxml_status status = read_uint32_var(&decoder->reader, &type_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &occurrence_byte);
    }
    if (status == SXML_STATUS_OK && occurrence_byte > (uint8_t)SXML_OCCURRENCE_ZERO_OR_MORE) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_program_decoder_resolve_type(decoder, type_id, &sequence_type->item_type);
    }
    if (status == SXML_STATUS_OK) {
        sequence_type->occurrence = (sxml_occurrence)occurrence_byte;
    }
    return status;
}

static sxml_status encode_function_target(sxml_program_encoder *encoder,
                                          sxml_ir_function_target target) {
    sxml_status status = sxml_binary_write_uint8(&encoder->body, (uint8_t)target.target_kind);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (target.target_kind) {
    case SXML_IR_FUNCTION_TARGET_KIND_NONE:
        return SXML_STATUS_OK;
    case SXML_IR_FUNCTION_TARGET_KIND_NATIVE: {
        uint32_t symbol_id = 0;
        status = sxml_program_encoder_intern_native(encoder, target.native_function, &symbol_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, symbol_id);
        }
        return status;
    }
    case SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION:
        return sxml_binary_write_varuint(&encoder->body, target.function.value);
    case SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR: {
        uint32_t type_id = 0;
        status = sxml_program_encoder_intern_type(encoder, target.constructor_type, &type_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, type_id);
        }
        return status;
    }
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status decode_function_target(sxml_program_decoder *decoder,
                                          sxml_ir_function_target *target) {
    uint8_t kind_byte = 0;
    sxml_status status = sxml_binary_read_uint8(&decoder->reader, &kind_byte);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (kind_byte > (uint8_t)SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    memset(target, 0, sizeof(*target));
    target->target_kind = (sxml_ir_function_target_kind)kind_byte;
    switch (target->target_kind) {
    case SXML_IR_FUNCTION_TARGET_KIND_NONE:
        return SXML_STATUS_OK;
    case SXML_IR_FUNCTION_TARGET_KIND_NATIVE: {
        uint32_t symbol_id = 0;
        status = read_uint32_var(&decoder->reader, &symbol_id);
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_decoder_resolve_native(decoder, symbol_id, &target->native_function);
        }
        return status;
    }
    case SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION:
        return read_uint32_var(&decoder->reader, &target->function.value);
    case SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR: {
        uint32_t type_id = 0;
        status = read_uint32_var(&decoder->reader, &type_id);
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_decoder_resolve_type(decoder, type_id, &target->constructor_type);
        }
        return status;
    }
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

static sxml_status encode_name_test(sxml_program_encoder *encoder, sxml_name_test test) {
    sxml_status status = sxml_binary_write_uint8(&encoder->body, (uint8_t)test.name_test_kind);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (test.name_test_kind) {
    case SXML_NAME_TEST_KIND_ANY_NAME:
        return SXML_STATUS_OK;
    case SXML_NAME_TEST_KIND_EXPANDED_NAME: {
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(encoder, test.expanded_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        return status;
    }
    case SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD: {
        uint32_t uri_id = 0;
        status = sxml_program_encoder_intern_uri(encoder, test.namespace_uri, &uri_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, uri_id);
        }
        return status;
    }
    case SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD:
        return sxml_binary_write_view(&encoder->body, test.local_name);
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status decode_name_test(sxml_program_decoder *decoder, sxml_name_test *test) {
    uint8_t kind_byte = 0;
    sxml_status status = sxml_binary_read_uint8(&decoder->reader, &kind_byte);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (kind_byte > (uint8_t)SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    memset(test, 0, sizeof(*test));
    test->name_test_kind = (sxml_name_test_kind)kind_byte;
    switch (test->name_test_kind) {
    case SXML_NAME_TEST_KIND_ANY_NAME:
        return SXML_STATUS_OK;
    case SXML_NAME_TEST_KIND_EXPANDED_NAME: {
        uint32_t name_id = 0;
        status = read_uint32_var(&decoder->reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(decoder, name_id, &test->expanded_name);
        }
        return status;
    }
    case SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD: {
        uint32_t uri_id = 0;
        status = read_uint32_var(&decoder->reader, &uri_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_uri(decoder, uri_id, &test->namespace_uri);
        }
        return status;
    }
    case SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD:
        return sxml_binary_read_view(&decoder->reader, &test->local_name);
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

static sxml_status encode_namespace_binding(sxml_program_encoder *encoder,
                                            sxml_namespace_binding binding) {
    uint32_t prefix_id = 0;
    uint32_t uri_id = 0;
    sxml_status status =
        sxml_program_encoder_intern_prefix(encoder, binding.namespace_prefix, &prefix_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_program_encoder_intern_uri(encoder, binding.namespace_uri, &uri_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, prefix_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, uri_id);
    }
    return status;
}

static sxml_status decode_namespace_binding(sxml_program_decoder *decoder,
                                            sxml_namespace_binding *binding) {
    uint32_t prefix_id = 0;
    uint32_t uri_id = 0;
    sxml_status status = read_uint32_var(&decoder->reader, &prefix_id);
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(&decoder->reader, &uri_id);
    }
    if (status == SXML_STATUS_OK) {
        status =
            sxml_program_decoder_resolve_prefix(decoder, prefix_id, &binding->namespace_prefix);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_program_decoder_resolve_uri(decoder, uri_id, &binding->namespace_uri);
    }
    return status;
}

typedef enum program_in_scope_schema_tag {
    PROGRAM_IN_SCOPE_SCHEMA_BUILTIN = 1,
    PROGRAM_IN_SCOPE_SCHEMA_FUNCTION_NAMESPACE = 2,
} program_in_scope_schema_tag;

static sxml_status encode_static_context(sxml_program_encoder *encoder,
                                         const sxml_ir_static_context *context) {
    sxml_status status =
        sxml_binary_write_varuint(&encoder->body, context->in_scope_schemas.schema_count);
    for (size_t schema_index = 0;
         status == SXML_STATUS_OK && schema_index < context->in_scope_schemas.schema_count;
         schema_index += 1U) {
        const sxml_schema *schema = context->in_scope_schemas.schemas[schema_index];
        if (schema != NULL && schema == encoder->processor->builtin_schema) {
            status = sxml_binary_write_uint8(&encoder->body,
                                             (uint8_t)PROGRAM_IN_SCOPE_SCHEMA_BUILTIN);
        } else if (schema != NULL && schema == encoder->processor->function_namespace_schema) {
            status = sxml_binary_write_uint8(&encoder->body,
                                             (uint8_t)PROGRAM_IN_SCOPE_SCHEMA_FUNCTION_NAMESPACE);
        } else {
            return SXML_STATUS_UNSUPPORTED_FEATURE;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body,
                                           context->decimal_formats.decimal_format_count);
    }
    for (size_t format_index = 0;
         status == SXML_STATUS_OK && format_index < context->decimal_formats.decimal_format_count;
         format_index += 1U) {
        const sxml_decimal_format *format = &context->decimal_formats.decimal_formats[format_index];
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(encoder, format->format_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, format->decimal_format_properties.decimal_format_property_count);
        }
        for (size_t prop_index = 0;
             status == SXML_STATUS_OK &&
             prop_index < format->decimal_format_properties.decimal_format_property_count;
             prop_index += 1U) {
            const sxml_decimal_format_property property =
                format->decimal_format_properties.decimal_format_properties[prop_index];
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)property.property_kind);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_view(&encoder->body, property.property_value);
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_view(&encoder->body, context->default_collation_uri);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body,
                                           context->collation_bindings.collation_binding_count);
    }
    for (size_t binding_index = 0;
         status == SXML_STATUS_OK &&
         binding_index < context->collation_bindings.collation_binding_count;
         binding_index += 1U) {
        const sxml_collation_binding binding =
            context->collation_bindings.collation_bindings[binding_index];
        status = sxml_binary_write_view(&encoder->body, binding.collation_uri);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, binding.target_collation_uri);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, context->package_number);
    }
    return status;
}

typedef struct decoded_static_context_storage {
    const sxml_schema **schemas;
    sxml_decimal_format *formats;
    sxml_decimal_format_property **format_properties;
    size_t format_count;
    sxml_collation_binding *collation_bindings;
} decoded_static_context_storage;

typedef struct static_context_decode_context {
    sxml_program_decoder *decoder;
    const sxml_program_ir_decode_options *options;
} static_context_decode_context;

static void release_static_context_storage(sxml_allocator allocator,
                                           decoded_static_context_storage *storage) {
    sxml_allocator_release(allocator, (void *)storage->schemas);
    if (storage->format_properties != NULL) {
        for (size_t format_index = 0; format_index < storage->format_count; format_index += 1U) {
            sxml_allocator_release(allocator, storage->format_properties[format_index]);
        }
        sxml_allocator_release(allocator, storage->format_properties);
    }
    sxml_allocator_release(allocator, storage->formats);
    sxml_allocator_release(allocator, storage->collation_bindings);
    memset(storage, 0, sizeof(*storage));
}

static sxml_status resolve_builtin_schema(static_context_decode_context decode_context,
                                          program_in_scope_schema_tag tag,
                                          const sxml_schema **schema) {
    sxml_processor *processor = decode_context.decoder->processor;
    const sxml_program_ir_decode_options *options = decode_context.options;
    const sxml_optional_feature_definition *feature_definition =
        processor->optional_features.slots[SXML_OPTIONAL_FEATURE_KIND_BUILTIN_SCHEMAS].definition;
    const sxml_builtin_schemas_feature_operations *feature_operations =
        feature_definition != NULL
            ? (const sxml_builtin_schemas_feature_operations *)feature_definition->operations
            : NULL;
    if (tag == PROGRAM_IN_SCOPE_SCHEMA_BUILTIN) {
        if (options != NULL && options->get_builtin_schema != NULL) {
            return options->get_builtin_schema(processor, schema);
        }
        if (feature_operations != NULL && feature_operations->get_builtin_schema != NULL) {
            return feature_operations->get_builtin_schema(processor, schema);
        }
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    if (tag == PROGRAM_IN_SCOPE_SCHEMA_FUNCTION_NAMESPACE) {
        if (options != NULL && options->get_function_namespace_schema != NULL) {
            return options->get_function_namespace_schema(processor, schema);
        }
        if (feature_operations != NULL &&
            feature_operations->get_function_namespace_schema != NULL) {
            return feature_operations->get_function_namespace_schema(processor, schema);
        }
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

static sxml_status decode_static_context(static_context_decode_context decode_context,
                                         sxml_ir_static_context *context,
                                         decoded_static_context_storage *storage) {
    sxml_program_decoder *decoder = decode_context.decoder;
    memset(context, 0, sizeof(*context));
    memset(storage, 0, sizeof(*storage));
    uint64_t schema_count = 0;
    sxml_status status = sxml_binary_read_varuint(&decoder->reader, &schema_count);
    if (status == SXML_STATUS_OK && schema_count > SXML_PROGRAM_IR_MAX_ITEMS) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && schema_count > 0) {
        void *schemas_memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)schema_count *
                                                    sizeof(const sxml_schema *),
                                      .alignment = alignof(const sxml_schema *)},
            &schemas_memory);
        storage->schemas = (const sxml_schema **)schemas_memory;
        for (size_t schema_index = 0;
             status == SXML_STATUS_OK && schema_index < (size_t)schema_count; schema_index += 1U) {
            uint8_t tag_byte = 0;
            status = sxml_binary_read_uint8(&decoder->reader, &tag_byte);
            if (status == SXML_STATUS_OK &&
                tag_byte != (uint8_t)PROGRAM_IN_SCOPE_SCHEMA_BUILTIN &&
                tag_byte != (uint8_t)PROGRAM_IN_SCOPE_SCHEMA_FUNCTION_NAMESPACE) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK) {
                status = resolve_builtin_schema(decode_context,
                                                (program_in_scope_schema_tag)tag_byte,
                                                &storage->schemas[schema_index]);
            }
        }
        if (status == SXML_STATUS_OK) {
            context->in_scope_schemas =
                (sxml_schema_view){.schemas = storage->schemas, .schema_count = (size_t)schema_count};
        }
    }
    uint64_t format_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &format_count);
    }
    if (status == SXML_STATUS_OK && format_count > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && format_count > 0) {
        void *formats_memory = NULL;
        void *props_memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)format_count *
                                                    sizeof(sxml_decimal_format),
                                      .alignment = alignof(sxml_decimal_format)},
            &formats_memory);
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                decoder->allocator,
                (sxml_allocation_request){.byte_count = (size_t)format_count *
                                                        sizeof(sxml_decimal_format_property *),
                                          .alignment = alignof(sxml_decimal_format_property *)},
                &props_memory);
        }
        storage->formats = (sxml_decimal_format *)formats_memory;
        storage->format_properties = (sxml_decimal_format_property **)props_memory;
        if (status == SXML_STATUS_OK) {
            memset(storage->formats, 0, (size_t)format_count * sizeof(sxml_decimal_format));
            memset(storage->format_properties, 0,
                   (size_t)format_count * sizeof(sxml_decimal_format_property *));
            storage->format_count = (size_t)format_count;
        }
        for (size_t format_index = 0;
             status == SXML_STATUS_OK && format_index < (size_t)format_count; format_index += 1U) {
            uint32_t name_id = 0;
            uint64_t prop_count = 0;
            status = read_uint32_var(&decoder->reader, &name_id);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_name(
                    decoder, name_id, &storage->formats[format_index].format_name);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_varuint(&decoder->reader, &prop_count);
            }
            if (status == SXML_STATUS_OK && prop_count > SXML_PROGRAM_IR_MAX_ITEMS) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK && prop_count > 0) {
                void *array_memory = NULL;
                status = sxml_allocator_allocate(
                    decoder->allocator,
                    (sxml_allocation_request){.byte_count = (size_t)prop_count *
                                                            sizeof(sxml_decimal_format_property),
                                              .alignment = alignof(sxml_decimal_format_property)},
                    &array_memory);
                sxml_decimal_format_property *properties =
                    (sxml_decimal_format_property *)array_memory;
                storage->format_properties[format_index] = properties;
                for (size_t prop_index = 0;
                     status == SXML_STATUS_OK && prop_index < (size_t)prop_count;
                     prop_index += 1U) {
                    uint8_t kind_byte = 0;
                    status = sxml_binary_read_uint8(&decoder->reader, &kind_byte);
                    if (status == SXML_STATUS_OK &&
                        kind_byte > (uint8_t)SXML_DECIMAL_FORMAT_PROPERTY_MINUS_SIGN) {
                        status = SXML_STATUS_MALFORMED_INPUT;
                    }
                    if (status == SXML_STATUS_OK) {
                        properties[prop_index].property_kind =
                            (sxml_decimal_format_property_kind)kind_byte;
                        status = sxml_binary_read_view(&decoder->reader,
                                                       &properties[prop_index].property_value);
                    }
                }
                if (status == SXML_STATUS_OK) {
                    storage->formats[format_index].decimal_format_properties =
                        (sxml_decimal_format_property_view){
                            .decimal_format_properties = properties,
                            .decimal_format_property_count = (size_t)prop_count};
                }
            }
        }
        if (status == SXML_STATUS_OK) {
            context->decimal_formats = (sxml_decimal_format_view){
                .decimal_formats = storage->formats, .decimal_format_count = (size_t)format_count};
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_view(&decoder->reader, &context->default_collation_uri);
    }
    uint64_t binding_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &binding_count);
    }
    if (status == SXML_STATUS_OK && binding_count > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && binding_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)binding_count *
                                                    sizeof(sxml_collation_binding),
                                      .alignment = alignof(sxml_collation_binding)},
            &memory);
        storage->collation_bindings = (sxml_collation_binding *)memory;
        for (size_t binding_index = 0;
             status == SXML_STATUS_OK && binding_index < (size_t)binding_count;
             binding_index += 1U) {
            status = sxml_binary_read_view(&decoder->reader,
                                           &storage->collation_bindings[binding_index].collation_uri);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_view(
                    &decoder->reader,
                    &storage->collation_bindings[binding_index].target_collation_uri);
            }
        }
        if (status == SXML_STATUS_OK) {
            context->collation_bindings = (sxml_collation_binding_view){
                .collation_bindings = storage->collation_bindings,
                .collation_binding_count = (size_t)binding_count};
        }
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(&decoder->reader, &context->package_number);
    }
    if (status != SXML_STATUS_OK) {
        release_static_context_storage(decoder->allocator, storage);
    }
    return status;
}

/* ----------------------------------------------------- IR unit encoder */

static sxml_status encode_expression(sxml_program_encoder *encoder,
                                     const sxml_ir_expression *expression) {
    sxml_status status =
        sxml_binary_write_uint8(&encoder->body, (uint8_t)expression->expression_kind);
    if (status == SXML_STATUS_OK) {
        status = encode_source_span(&encoder->body, expression->source_span);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, expression->item_demand);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, expression->deferred_input.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body,
                                         expression->has_nonempty_deferred_input ? 1U : 0U);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }

    switch (expression->expression_kind) {
    case SXML_IR_EXPRESSION_KIND_NONE:
    case SXML_IR_EXPRESSION_KIND_COUNT:
        return SXML_STATUS_INVALID_ARGUMENT;
    case SXML_IR_EXPRESSION_KIND_ATOM:
        return encode_atom(&encoder->body, expression->atom);
    case SXML_IR_EXPRESSION_KIND_LET: {
        const sxml_ir_let *let = &expression->let;
        const uint8_t flags =
            (uint8_t)((let->is_content ? 1U : 0U) | (let->is_deferred ? 2U : 0U) |
                      (let->has_single_reader ? 4U : 0U) |
                      (let->named_dispatch != NULL ? 8U : 0U));
        status = sxml_binary_write_varuint(&encoder->body, let->variable.value);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, let->bound_expression.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, let->body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, flags);
        }
        if (status == SXML_STATUS_OK && let->named_dispatch != NULL) {
            const sxml_ir_named_dispatch *dispatch = let->named_dispatch;
            status = encode_atom(&encoder->body, dispatch->input);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, dispatch->default_branch.value);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, dispatch->case_count);
            }
            for (size_t case_index = 0;
                 status == SXML_STATUS_OK && case_index < dispatch->case_count; case_index += 1U) {
                uint32_t name_id = 0;
                status = sxml_program_encoder_intern_name(encoder, dispatch->cases[case_index].name,
                                                          &name_id);
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_varuint(&encoder->body, name_id);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_binary_write_varuint(&encoder->body,
                                                       dispatch->cases[case_index].branch.value);
                }
            }
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_SEQUENCE:
        status = sxml_binary_write_varuint(&encoder->body, expression->sequence.first_atom_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->sequence.atom_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_CONDITIONAL:
        status = encode_atom(&encoder->body, expression->conditional.condition);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->conditional.then_branch.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->conditional.else_branch.value);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_BINARY:
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)expression->binary.operator);
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, expression->binary.left_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, expression->binary.right_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->binary.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->binary.namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->binary.module_number);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_UNARY:
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)expression->unary.operator);
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, expression->unary.operand);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION:
        return sxml_binary_write_varuint(&encoder->body,
                                         expression->function_definition.function.value);
    case SXML_IR_EXPRESSION_KIND_FUNCTION_REFERENCE: {
        uint32_t signature_id = 0;
        status = encode_function_target(encoder, expression->function_reference.target);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->function_reference.arity);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_type(
                encoder, expression->function_reference.signature, &signature_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, signature_id);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_STATIC_CALL:
        status = encode_function_target(encoder, expression->static_call.target);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->static_call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->static_call.arguments.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, expression->static_call.module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body,
                expression->static_call.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->static_call.namespace_bindings.namespace_binding_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL:
        status = encode_atom(&encoder->body, expression->dynamic_call.function_item);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->dynamic_call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->dynamic_call.arguments.atom_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_LOOKUP:
        status = encode_atom(&encoder->body, expression->lookup.value);
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, expression->lookup.key);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_MAP:
        status = encode_atom(&encoder->body, expression->map.input);
        if (status == SXML_STATUS_OK) {
            status = encode_focus(&encoder->body, expression->map.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->map.body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->map.flags);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_FILTER:
        status = encode_atom(&encoder->body, expression->filter.input);
        if (status == SXML_STATUS_OK) {
            status = encode_focus(&encoder->body, expression->filter.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->filter.predicate.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->filter.index.key.value);
        }
        if (status == SXML_STATUS_OK && expression->filter.index.key.value != 0) {
            status =
                sxml_binary_write_varuint(&encoder->body, expression->filter.index.probe.value);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_uint8(&encoder->body,
                                                 (uint8_t)expression->filter.index.key_operator);
            }
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_QUANTIFIED:
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)expression->quantified.quantifier);
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, expression->quantified.input);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, expression->quantified.variable.value);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, expression->quantified.condition.value);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_SORT:
        status = encode_atom(&encoder->body, expression->sort.input);
        if (status == SXML_STATUS_OK) {
            status = encode_focus(&encoder->body, expression->sort.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->sort.keys.first_sort_key_index);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, expression->sort.keys.sort_key_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_STEP: {
        uint32_t node_test_id = 0;
        const uint8_t flags = (uint8_t)((expression->step.has_qualified_name_test ? 1U : 0U) |
                                        (expression->step.is_xnode_type_test ? 2U : 0U));
        status = encode_atom(&encoder->body, expression->step.origin);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)expression->step.axis);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_encoder_intern_type(encoder, expression->step.node_test, &node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, flags);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER:
        return encode_atom(&encoder->body, expression->document_order.input);
    case SXML_IR_EXPRESSION_KIND_CAST:
    case SXML_IR_EXPRESSION_KIND_CASTABLE: {
        uint32_t target_id = 0;
        status = encode_atom(&encoder->body, expression->cast.value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_type(encoder, expression->cast.target_type,
                                                      &target_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, target_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, expression->cast.allows_empty ? 1U : 0U);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->cast.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->cast.namespace_bindings.namespace_binding_count);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_INSTANCE_OF:
    case SXML_IR_EXPRESSION_KIND_TREAT:
        status = encode_atom(&encoder->body, expression->type_test.value);
        if (status == SXML_STATUS_OK) {
            status = encode_sequence_type(encoder, expression->type_test.sequence_type);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_COERCE:
        status = encode_atom(&encoder->body, expression->coercion.value);
        if (status == SXML_STATUS_OK) {
            status = encode_sequence_type(encoder, expression->coercion.sequence_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)expression->coercion.role);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_uint8(&encoder->body, expression->coercion.is_identity ? 1U : 0U);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR:
        status = sxml_binary_write_varuint(
            &encoder->body, expression->map_constructor.entries.first_map_entry_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->map_constructor.entries.map_entry_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR:
        status = sxml_binary_write_uint8(&encoder->body,
                                         (uint8_t)expression->array_constructor.array_form);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->array_constructor.members.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->array_constructor.members.atom_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_RAISE:
        status = sxml_binary_write_varuint(&encoder->body, (uint64_t)expression->raise.error_status);
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_view(&encoder->body, expression->raise.error_code.namespace_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, expression->raise.error_code.local_name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body,
                                            expression->raise.error_code.namespace_prefix);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, expression->raise.description);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_TRY_CATCH:
        status = sxml_binary_write_varuint(&encoder->body, expression->try_catch.body.value);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->try_catch.catch_clauses.first_catch_clause_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, expression->try_catch.catch_clauses.catch_clause_count);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, expression->try_catch.finally_body.value);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ATTRIBUTE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_NAMESPACE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_COMMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_SHALLOW_COPY: {
        const sxml_ir_node_construction *node = &expression->node_construction;
        status = encode_atom(&encoder->body, node->name);
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, node->value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node->content.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, node->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               node->namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               node->name_namespaces.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               node->name_namespaces.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node->construction_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node->module_number);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_APPLY_TEMPLATES: {
        const sxml_ir_apply_templates *apply = &expression->apply_templates;
        status = encode_atom(&encoder->body, apply->select);
        if (status == SXML_STATUS_OK) {
            status = encode_focus(&encoder->body, apply->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, apply->mode.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)apply->rule_search);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, apply->parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, apply->tunnel_parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, apply->separator);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_STREAM: {
        const sxml_ir_stream *stream = &expression->stream;
        uint32_t node_test_id = 0;
        status = encode_atom(&encoder->body, stream->origin);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)stream->axis);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_type(encoder, stream->node_test, &node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->predicate.value);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_focus(&encoder->body, stream->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->position_counter.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->fold.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.initial.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.start.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.end.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.descend.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.capture.value);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_GLOBAL_READ:
        status = sxml_binary_write_varuint(&encoder->body, expression->global_read.global.value);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->global_read.body.value);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_MERGE:
        status = encode_atom(&encoder->body, expression->merge.tuples);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->merge.streams.first_merge_stream_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               expression->merge.streams.merge_stream_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->merge.heads.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->merge.order.value);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_focus(&encoder->body, expression->merge.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, expression->merge.body.value);
        }
        return status;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

sxml_status sxml_program_encode_ir_unit(sxml_program_encoder *encoder, const sxml_ir_unit *unit) {
    if (encoder == NULL || unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    /* Metadata + static context. */
    const uint8_t unit_flags = (uint8_t)((unit->has_static_base_uri ? 1U : 0U) |
                                         (unit->is_untrusted ? 2U : 0U) |
                                         (unit->reads_source_locations ? 4U : 0U));
    sxml_status status = sxml_binary_write_view(&encoder->body, unit->source_name);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, unit_flags);
    }
    if (status == SXML_STATUS_OK && unit->has_static_base_uri) {
        status = sxml_binary_write_view(&encoder->body, unit->static_base_uri);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_static_context(encoder, &unit->static_context);
    }

    /* Modules (1-based). */
    const uint32_t module_entries = unit->module_count > 1U ? unit->module_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, module_entries);
    }
    for (uint32_t module_number = 1U; status == SXML_STATUS_OK && module_number < unit->module_count;
         module_number += 1U) {
        const sxml_ir_module *module = &unit->modules[module_number];
        const uint8_t module_flags = (uint8_t)((module->has_static_context ? 1U : 0U) |
                                               (module->has_static_namespaces ? 2U : 0U));
        status = sxml_binary_write_view(&encoder->body, module->source_name);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, module->static_base_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, module_flags);
        }
        if (status == SXML_STATUS_OK && module->has_static_context) {
            status = encode_static_context(encoder, &module->static_context);
        }
        if (status == SXML_STATUS_OK && module->has_static_namespaces) {
            status = sxml_binary_write_varuint(
                &encoder->body, module->static_namespaces.namespace_binding_count);
            for (size_t binding_index = 0;
                 status == SXML_STATUS_OK &&
                 binding_index < module->static_namespaces.namespace_binding_count;
                 binding_index += 1U) {
                status = encode_namespace_binding(
                    encoder, module->static_namespaces.namespace_bindings[binding_index]);
            }
        }
    }

    /* Section 2: Constant pool (1-based). */
    const uint32_t constant_entries = unit->constant_count > 1U ? unit->constant_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, constant_entries);
    }
    for (uint32_t constant_number = 1U;
         status == SXML_STATUS_OK && constant_number < unit->constant_count; constant_number += 1U) {
        status = sxml_program_encode_sequence(encoder, unit->constants[constant_number]);
    }

    /* Flat helper tables (1-based). */
    const uint32_t atom_entries = unit->atom_count > 1U ? unit->atom_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, atom_entries);
    }
    for (uint32_t atom_index = 1U; status == SXML_STATUS_OK && atom_index < unit->atom_count;
         atom_index += 1U) {
        status = encode_atom(&encoder->body, unit->atoms[atom_index]);
    }

    const uint32_t map_entry_entries = unit->map_entry_count > 1U ? unit->map_entry_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, map_entry_entries);
    }
    for (uint32_t entry_index = 1U; status == SXML_STATUS_OK && entry_index < unit->map_entry_count;
         entry_index += 1U) {
        status = encode_atom(&encoder->body, unit->map_entries[entry_index].key);
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, unit->map_entries[entry_index].value);
        }
    }

    const uint32_t sort_key_entries = unit->sort_key_count > 1U ? unit->sort_key_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, sort_key_entries);
    }
    for (uint32_t key_index = 1U; status == SXML_STATUS_OK && key_index < unit->sort_key_count;
         key_index += 1U) {
        const sxml_ir_sort_key key = unit->sort_keys[key_index];
        const uint8_t key_flags =
            (uint8_t)(((key.direction == SXML_IR_SORT_DIRECTION_DESCENDING) ? 1U : 0U) |
                      ((key.empty_order == SXML_IR_EMPTY_ORDER_GREATEST) ? 2U : 0U) |
                      (key.is_composite ? 4U : 0U));
        status = sxml_binary_write_varuint(&encoder->body, key.key.value);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, key_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, key.collation);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_atom(&encoder->body, key.order);
        }
    }

    const uint32_t name_test_entries = unit->name_test_count > 1U ? unit->name_test_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, name_test_entries);
    }
    for (uint32_t test_index = 1U; status == SXML_STATUS_OK && test_index < unit->name_test_count;
         test_index += 1U) {
        status = encode_name_test(encoder, unit->name_tests[test_index]);
    }

    const uint32_t catch_entries =
        unit->catch_clause_count > 1U ? unit->catch_clause_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, catch_entries);
    }
    for (uint32_t clause_index = 1U;
         status == SXML_STATUS_OK && clause_index < unit->catch_clause_count; clause_index += 1U) {
        const sxml_ir_catch_clause clause = unit->catch_clauses[clause_index];
        status = sxml_binary_write_varuint(&encoder->body, clause.error_tests.first_name_test_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, clause.error_tests.name_test_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, clause.error_details.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, clause.handler.value);
        }
    }

    const uint32_t merge_entries =
        unit->merge_stream_count > 1U ? unit->merge_stream_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, merge_entries);
    }
    for (uint32_t merge_index = 1U;
         status == SXML_STATUS_OK && merge_index < unit->merge_stream_count; merge_index += 1U) {
        status = encode_atom(&encoder->body, unit->merge_streams[merge_index].anchors);
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, unit->merge_streams[merge_index].stream.value);
        }
    }

    const uint32_t ns_entries =
        unit->namespace_binding_count > 1U ? unit->namespace_binding_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, ns_entries);
    }
    for (uint32_t binding_index = 1U;
         status == SXML_STATUS_OK && binding_index < unit->namespace_binding_count;
         binding_index += 1U) {
        status = encode_namespace_binding(encoder, unit->namespace_bindings[binding_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body,
                                           unit->static_namespaces.first_namespace_binding_index);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body,
                                           unit->static_namespaces.namespace_binding_count);
    }

    const uint32_t rule_entries =
        unit->template_rule_count > 1U ? unit->template_rule_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, rule_entries);
    }
    for (uint32_t rule_index = 1U;
         status == SXML_STATUS_OK && rule_index < unit->template_rule_count; rule_index += 1U) {
        const sxml_ir_template_rule rule = unit->template_rules[rule_index];
        status = sxml_binary_write_varuint(&encoder->body, rule.match_function.value);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, rule.template_function.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_double(&encoder->body, rule.priority);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varsint(&encoder->body, rule.import_precedence);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varsint(&encoder->body, rule.lowest_imported_precedence);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, rule.declaration_order);
        }
    }

    const uint32_t rule_number_entries =
        unit->rule_number_count > 1U ? unit->rule_number_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, rule_number_entries);
    }
    for (uint32_t number_index = 1U;
         status == SXML_STATUS_OK && number_index < unit->rule_number_count; number_index += 1U) {
        status = sxml_binary_write_varuint(&encoder->body, unit->rule_numbers[number_index]);
    }

    const uint32_t bucket_entries = unit->rule_bucket_count > 1U ? unit->rule_bucket_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, bucket_entries);
    }
    for (uint32_t bucket_index = 1U;
         status == SXML_STATUS_OK && bucket_index < unit->rule_bucket_count; bucket_index += 1U) {
        const sxml_ir_rule_bucket bucket = unit->rule_buckets[bucket_index];
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(encoder, bucket.node_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)bucket.item_category);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, bucket.rules.first_rule_number_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, bucket.rules.rule_number_count);
        }
    }

    const uint32_t mode_entries = unit->mode_count > 1U ? unit->mode_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, mode_entries);
    }
    for (uint32_t mode_index = 1U; status == SXML_STATUS_OK && mode_index < unit->mode_count;
         mode_index += 1U) {
        const sxml_ir_mode mode = unit->modes[mode_index];
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(encoder, mode.mode_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               mode.template_rules.first_template_rule_index);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, mode.template_rules.template_rule_count);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_binary_write_varuint(&encoder->body, mode.rule_buckets.first_rule_bucket_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, mode.rule_buckets.rule_bucket_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)mode.built_in_rule);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, mode.built_in_template.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, mode.fails_on_multiple_match ? 1U : 0U);
        }
    }

    /* Globals (1-based). */
    const uint32_t global_entries =
        unit->global_variable_count > 1U ? unit->global_variable_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, global_entries);
    }
    for (uint32_t global_index = 1U;
         status == SXML_STATUS_OK && global_index < unit->global_variable_count;
         global_index += 1U) {
        const sxml_ir_global_variable global = unit->global_variables[global_index];
        uint32_t name_id = 0;
        const uint8_t global_flags = (uint8_t)((global.is_external ? 1U : 0U) |
                                               (global.is_stylesheet_parameter ? 2U : 0U));
        status = sxml_program_encoder_intern_name(encoder, global.variable_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_sequence_type(encoder, global.declared_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, global.initializer.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, global_flags);
        }
    }

    /* Functions (1-based). */
    const uint32_t function_entries = unit->function_count > 1U ? unit->function_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, function_entries);
    }
    for (uint32_t function_index = 1U;
         status == SXML_STATUS_OK && function_index < unit->function_count; function_index += 1U) {
        const sxml_ir_function *function = &unit->functions[function_index];
        uint32_t name_id = 0;
        uint32_t signature_id = 0;
        status = sxml_program_encoder_intern_name(encoder, function->function_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_type(encoder, function->signature, &signature_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, signature_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, function->parameter_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               function->captured_variables.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               function->captured_variables.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, function->defining_function.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, function->slot_count);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_focus(&encoder->body, function->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, function->body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_source_span(&encoder->body, function->source_span);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, function->module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, function->is_private ? 1U : 0U);
        }
        const sxml_function_annotation_view annotations = function->function_annotations;
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, annotations.function_annotation_count);
        }
        for (size_t annotation_index = 0;
             status == SXML_STATUS_OK && annotation_index < annotations.function_annotation_count;
             annotation_index += 1U) {
            const sxml_function_annotation annotation =
                annotations.function_annotations[annotation_index];
            uint32_t annotation_name_id = 0;
            status = sxml_program_encoder_intern_name(encoder, annotation.annotation_name,
                                                      &annotation_name_id);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, annotation_name_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body,
                                                   annotation.annotation_values.item_count);
            }
            for (size_t value_index = 0;
                 status == SXML_STATUS_OK && value_index < annotation.annotation_values.item_count;
                 value_index += 1U) {
                status = sxml_program_encode_item(encoder,
                                                  annotation.annotation_values.items[value_index]);
            }
        }
    }

    /* Expressions (1-based). */
    const uint32_t expression_entries =
        unit->expression_count > 1U ? unit->expression_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, expression_entries);
    }
    for (uint32_t expression_index = 1U;
         status == SXML_STATUS_OK && expression_index < unit->expression_count;
         expression_index += 1U) {
        status = encode_expression(encoder, &unit->expressions[expression_index]);
    }

    return status;
}

/* ----------------------------------------------------- IR unit decoder */

static bool bucket_comes_before(sxml_ir_rule_bucket left, sxml_ir_rule_bucket right) {
    if (left.item_category != right.item_category) {
        return left.item_category < right.item_category;
    }
    return left.node_name.index < right.node_name.index;
}

static void sift_down_buckets(sxml_ir_rule_bucket *buckets, size_t start_index, size_t count) {
    size_t root = start_index;
    while (root * 2U + 1U < count) {
        size_t child = root * 2U + 1U;
        if (child + 1U < count && bucket_comes_before(buckets[child], buckets[child + 1U])) {
            child += 1U;
        }
        if (!bucket_comes_before(buckets[root], buckets[child])) {
            break;
        }
        const sxml_ir_rule_bucket swap = buckets[root];
        buckets[root] = buckets[child];
        buckets[child] = swap;
        root = child;
    }
}

static sxml_status sort_mode_rule_buckets(sxml_ir_unit *unit) {
    for (uint32_t mode_index = 1U; mode_index < unit->mode_count; mode_index += 1U) {
        const sxml_ir_rule_bucket_list list = unit->modes[mode_index].rule_buckets;
        if (list.rule_bucket_count <= 1U) {
            continue;
        }
        if (list.first_rule_bucket_index == 0 ||
            list.first_rule_bucket_index > unit->rule_bucket_count ||
            list.rule_bucket_count > unit->rule_bucket_count - list.first_rule_bucket_index) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        sxml_ir_rule_bucket *buckets = unit->rule_buckets + list.first_rule_bucket_index;
        const size_t count = list.rule_bucket_count;
        /* Iterative heapsort (O(n log n), zero C recursion, D71). */
        for (size_t offset = count / 2U; offset > 0U; offset -= 1U) {
            sift_down_buckets(buckets, offset - 1U, count);
        }
        for (size_t end = count - 1U; end > 0U; end -= 1U) {
            const sxml_ir_rule_bucket swap = buckets[0];
            buckets[0] = buckets[end];
            buckets[end] = swap;
            sift_down_buckets(buckets, 0U, end);
        }
        for (size_t bucket_index = 1U; bucket_index < count; bucket_index += 1U) {
            if (!bucket_comes_before(buckets[bucket_index - 1U], buckets[bucket_index])) {
                return SXML_STATUS_MALFORMED_INPUT;
            }
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status decode_expression(sxml_program_decoder *decoder, sxml_ir_unit *unit,
                                     sxml_ir_expression *expression) {
    memset(expression, 0, sizeof(*expression));
    uint8_t kind_byte = 0;
    uint8_t nonempty_deferred = 0;
    sxml_status status = sxml_binary_read_uint8(&decoder->reader, &kind_byte);
    if (status == SXML_STATUS_OK &&
        (kind_byte == 0U || kind_byte >= (uint8_t)SXML_IR_EXPRESSION_KIND_COUNT)) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    expression->expression_kind = (sxml_ir_expression_kind)kind_byte;
    if (status == SXML_STATUS_OK) {
        status = decode_source_span(&decoder->reader, &expression->source_span);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(&decoder->reader, &expression->item_demand);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_var(&decoder->reader, &expression->deferred_input.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &nonempty_deferred);
    }
    expression->has_nonempty_deferred_input = nonempty_deferred != 0;
    if (status != SXML_STATUS_OK) {
        return status;
    }

    switch (expression->expression_kind) {
    case SXML_IR_EXPRESSION_KIND_NONE:
    case SXML_IR_EXPRESSION_KIND_COUNT:
        return SXML_STATUS_MALFORMED_INPUT;
    case SXML_IR_EXPRESSION_KIND_ATOM:
        return decode_atom(&decoder->reader, &expression->atom);
    case SXML_IR_EXPRESSION_KIND_LET: {
        uint8_t flags = 0;
        status = read_uint32_var(&decoder->reader, &expression->let.variable.value);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->let.bound_expression.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->let.body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &flags);
        }
        expression->let.is_content = (flags & 1U) != 0;
        expression->let.is_deferred = (flags & 2U) != 0;
        expression->let.has_single_reader = (flags & 4U) != 0;
        if (status == SXML_STATUS_OK && (flags & 8U) != 0) {
            sxml_ir_atom input = {.atom_kind = SXML_IR_ATOM_KIND_NONE};
            uint32_t default_branch = 0;
            uint64_t case_count = 0;
            status = decode_atom(&decoder->reader, &input);
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader, &default_branch);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_varuint(&decoder->reader, &case_count);
            }
            if (status == SXML_STATUS_OK &&
                (case_count == 0 || case_count > SXML_PROGRAM_IR_MAX_ITEMS)) {
                return SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK) {
                const size_t total_bytes =
                    sizeof(sxml_ir_named_dispatch) + (size_t)case_count * sizeof(sxml_ir_named_case);
                void *memory = NULL;
                status = sxml_allocator_allocate(
                    unit->allocator,
                    (sxml_allocation_request){.byte_count = total_bytes,
                                              .alignment = alignof(sxml_ir_named_dispatch)},
                    &memory);
                if (status == SXML_STATUS_OK) {
                    sxml_ir_named_dispatch *dispatch = (sxml_ir_named_dispatch *)memory;
                    *dispatch = (sxml_ir_named_dispatch){
                        .next = unit->named_dispatches,
                        .input = input,
                        .default_branch = {.value = default_branch},
                        .case_count = (size_t)case_count,
                    };
                    unit->named_dispatches = dispatch;
                    expression->let.named_dispatch = dispatch;
                    for (size_t case_index = 0;
                         status == SXML_STATUS_OK && case_index < (size_t)case_count;
                         case_index += 1U) {
                        uint32_t name_id = 0;
                        status = read_uint32_var(&decoder->reader, &name_id);
                        if (status == SXML_STATUS_OK) {
                            status = sxml_program_decoder_resolve_name(
                                decoder, name_id, &dispatch->cases[case_index].name);
                        }
                        if (status == SXML_STATUS_OK) {
                            status = read_uint32_var(&decoder->reader,
                                                     &dispatch->cases[case_index].branch.value);
                        }
                    }
                }
            }
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_SEQUENCE:
        status = read_uint32_var(&decoder->reader, &expression->sequence.first_atom_index);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->sequence.atom_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_CONDITIONAL:
        status = decode_atom(&decoder->reader, &expression->conditional.condition);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->conditional.then_branch.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->conditional.else_branch.value);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_BINARY: {
        uint8_t operator_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &operator_byte);
        if (status == SXML_STATUS_OK &&
            operator_byte > (uint8_t)SXML_IR_BINARY_OPERATOR_CONCATENATE) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        expression->binary.operator = (sxml_ir_binary_operator)operator_byte;
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &expression->binary.left_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &expression->binary.right_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(
                &decoder->reader,
                &expression->binary.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(
                &decoder->reader, &expression->binary.namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->binary.module_number);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_UNARY: {
        uint8_t operator_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &operator_byte);
        if (status == SXML_STATUS_OK && operator_byte > (uint8_t)SXML_IR_UNARY_OPERATOR_MINUS) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        expression->unary.operator = (sxml_ir_unary_operator)operator_byte;
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &expression->unary.operand);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION:
        return read_uint32_var(&decoder->reader, &expression->function_definition.function.value);
    case SXML_IR_EXPRESSION_KIND_FUNCTION_REFERENCE: {
        uint32_t signature_id = 0;
        status = decode_function_target(decoder, &expression->function_reference.target);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->function_reference.arity);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &signature_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, signature_id,
                                                       &expression->function_reference.signature);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_STATIC_CALL:
        status = decode_function_target(decoder, &expression->static_call.target);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->static_call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status =
                read_uint32_var(&decoder->reader, &expression->static_call.arguments.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->static_call.module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(
                &decoder->reader,
                &expression->static_call.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(
                &decoder->reader,
                &expression->static_call.namespace_bindings.namespace_binding_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL:
        status = decode_atom(&decoder->reader, &expression->dynamic_call.function_item);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->dynamic_call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status =
                read_uint32_var(&decoder->reader, &expression->dynamic_call.arguments.atom_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_LOOKUP:
        status = decode_atom(&decoder->reader, &expression->lookup.value);
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &expression->lookup.key);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_MAP:
        status = decode_atom(&decoder->reader, &expression->map.input);
        if (status == SXML_STATUS_OK) {
            status = decode_focus(&decoder->reader, &expression->map.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->map.body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->map.flags);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_FILTER:
        status = decode_atom(&decoder->reader, &expression->filter.input);
        if (status == SXML_STATUS_OK) {
            status = decode_focus(&decoder->reader, &expression->filter.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->filter.predicate.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->filter.index.key.value);
        }
        if (status == SXML_STATUS_OK && expression->filter.index.key.value != 0) {
            uint8_t operator_byte = 0;
            status = read_uint32_var(&decoder->reader, &expression->filter.index.probe.value);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint8(&decoder->reader, &operator_byte);
            }
            if (status == SXML_STATUS_OK &&
                operator_byte > (uint8_t)SXML_IR_BINARY_OPERATOR_CONCATENATE) {
                return SXML_STATUS_MALFORMED_INPUT;
            }
            expression->filter.index.key_operator = (sxml_ir_binary_operator)operator_byte;
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_QUANTIFIED: {
        uint8_t quantifier_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &quantifier_byte);
        if (status == SXML_STATUS_OK && quantifier_byte > (uint8_t)SXML_IR_QUANTIFIER_EVERY) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        expression->quantified.quantifier = (sxml_ir_quantifier)quantifier_byte;
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &expression->quantified.input);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->quantified.variable.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->quantified.condition.value);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_SORT:
        status = decode_atom(&decoder->reader, &expression->sort.input);
        if (status == SXML_STATUS_OK) {
            status = decode_focus(&decoder->reader, &expression->sort.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->sort.keys.first_sort_key_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->sort.keys.sort_key_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_STEP: {
        uint8_t axis_byte = 0;
        uint32_t node_test_id = 0;
        uint8_t flags = 0;
        status = decode_atom(&decoder->reader, &expression->step.origin);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &axis_byte);
        }
        if (status == SXML_STATUS_OK && axis_byte > (uint8_t)SXML_AXIS_PRECEDING_OR_SELF) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        expression->step.axis = (sxml_axis)axis_byte;
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, node_test_id,
                                                       &expression->step.node_test);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &flags);
        }
        expression->step.has_qualified_name_test = (flags & 1U) != 0;
        expression->step.is_xnode_type_test = (flags & 2U) != 0;
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER:
        return decode_atom(&decoder->reader, &expression->document_order.input);
    case SXML_IR_EXPRESSION_KIND_CAST:
    case SXML_IR_EXPRESSION_KIND_CASTABLE: {
        uint32_t target_id = 0;
        uint8_t allows_empty_byte = 0;
        status = decode_atom(&decoder->reader, &expression->cast.value);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &target_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, target_id,
                                                       &expression->cast.target_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &allows_empty_byte);
        }
        expression->cast.allows_empty = allows_empty_byte != 0;
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(
                &decoder->reader,
                &expression->cast.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(
                &decoder->reader, &expression->cast.namespace_bindings.namespace_binding_count);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_INSTANCE_OF:
    case SXML_IR_EXPRESSION_KIND_TREAT:
        status = decode_atom(&decoder->reader, &expression->type_test.value);
        if (status == SXML_STATUS_OK) {
            status = decode_sequence_type(decoder, &expression->type_test.sequence_type);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_COERCE: {
        uint8_t role_byte = 0;
        uint8_t is_identity_byte = 0;
        status = decode_atom(&decoder->reader, &expression->coercion.value);
        if (status == SXML_STATUS_OK) {
            status = decode_sequence_type(decoder, &expression->coercion.sequence_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &role_byte);
        }
        if (status == SXML_STATUS_OK && role_byte > (uint8_t)SXML_IR_COERCION_ROLE_XSLT_BINDING) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        expression->coercion.role = (sxml_ir_coercion_role)role_byte;
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &is_identity_byte);
        }
        expression->coercion.is_identity = is_identity_byte != 0;
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR:
        status = read_uint32_var(&decoder->reader,
                                 &expression->map_constructor.entries.first_map_entry_index);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->map_constructor.entries.map_entry_count);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR: {
        uint8_t form_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &form_byte);
        if (status == SXML_STATUS_OK && form_byte > (uint8_t)SXML_IR_ARRAY_FORM_CURLY) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        expression->array_constructor.array_form = (sxml_ir_array_form)form_byte;
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->array_constructor.members.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->array_constructor.members.atom_count);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_RAISE: {
        uint32_t error_status_value = 0;
        sxml_byte_view uri_view = {.bytes = NULL, .byte_count = 0};
        sxml_byte_view local_view = {.bytes = NULL, .byte_count = 0};
        sxml_byte_view prefix_view = {.bytes = NULL, .byte_count = 0};
        sxml_byte_view description_view = {.bytes = NULL, .byte_count = 0};
        status = read_uint32_var(&decoder->reader, &error_status_value);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &uri_view);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &local_view);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &prefix_view);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &description_view);
        }
        expression->raise.error_status = (sxml_status)error_status_value;
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_intern_text(unit, uri_view,
                                              &expression->raise.error_code.namespace_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_intern_text(unit, local_view,
                                              &expression->raise.error_code.local_name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_intern_text(unit, prefix_view,
                                              &expression->raise.error_code.namespace_prefix);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_ir_unit_intern_text(unit, description_view, &expression->raise.description);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_TRY_CATCH:
        status = read_uint32_var(&decoder->reader, &expression->try_catch.body.value);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->try_catch.catch_clauses.first_catch_clause_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->try_catch.catch_clauses.catch_clause_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->try_catch.finally_body.value);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ATTRIBUTE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_NAMESPACE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_COMMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_SHALLOW_COPY: {
        sxml_ir_node_construction *node = &expression->node_construction;
        status = decode_atom(&decoder->reader, &node->name);
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &node->value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &node->content.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &node->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &node->namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &node->name_namespaces.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status =
                read_uint32_var(&decoder->reader, &node->name_namespaces.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &node->construction_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &node->module_number);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_APPLY_TEMPLATES: {
        sxml_ir_apply_templates *apply = &expression->apply_templates;
        uint8_t search_byte = 0;
        status = decode_atom(&decoder->reader, &apply->select);
        if (status == SXML_STATUS_OK) {
            status = decode_focus(&decoder->reader, &apply->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &apply->mode.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &search_byte);
        }
        if (status == SXML_STATUS_OK && search_byte > (uint8_t)SXML_IR_RULE_SEARCH_IMPORTED_ONLY) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        apply->rule_search = (sxml_ir_rule_search)search_byte;
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &apply->parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &apply->tunnel_parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_atom(&decoder->reader, &apply->separator);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_STREAM: {
        sxml_ir_stream *stream = &expression->stream;
        uint8_t axis_byte = 0;
        uint32_t node_test_id = 0;
        status = decode_atom(&decoder->reader, &stream->origin);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &axis_byte);
        }
        if (status == SXML_STATUS_OK && axis_byte > (uint8_t)SXML_AXIS_PRECEDING_OR_SELF) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        stream->axis = (sxml_axis)axis_byte;
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, node_test_id, &stream->node_test);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->predicate.value);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_focus(&decoder->reader, &stream->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->position_counter.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->fold.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->accumulators.initial.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->accumulators.start.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->accumulators.end.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->accumulators.descend.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &stream->accumulators.capture.value);
        }
        return status;
    }
    case SXML_IR_EXPRESSION_KIND_GLOBAL_READ:
        status = read_uint32_var(&decoder->reader, &expression->global_read.global.value);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->global_read.body.value);
        }
        return status;
    case SXML_IR_EXPRESSION_KIND_MERGE:
        status = decode_atom(&decoder->reader, &expression->merge.tuples);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &expression->merge.streams.first_merge_stream_index);
        }
        if (status == SXML_STATUS_OK) {
            status =
                read_uint32_var(&decoder->reader, &expression->merge.streams.merge_stream_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->merge.heads.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->merge.order.value);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_focus(&decoder->reader, &expression->merge.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &expression->merge.body.value);
        }
        return status;
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

static sxml_status validate_named_dispatches(const sxml_ir_unit *unit) {
    for (const sxml_ir_named_dispatch *dispatch = unit->named_dispatches; dispatch != NULL;
         dispatch = dispatch->next) {
        if (dispatch->default_branch.value == 0 ||
            dispatch->default_branch.value >= unit->expression_count) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        for (size_t case_index = 0; case_index < dispatch->case_count; case_index += 1U) {
            if (dispatch->cases[case_index].branch.value == 0 ||
                dispatch->cases[case_index].branch.value >= unit->expression_count) {
                return SXML_STATUS_MALFORMED_INPUT;
            }
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status decode_function_annotations(sxml_program_decoder *decoder, sxml_ir_unit *unit,
                                               sxml_function_annotation_view *result) {
    *result = (sxml_function_annotation_view){.function_annotations = NULL,
                                              .function_annotation_count = 0};
    uint64_t count = 0;
    sxml_status status = sxml_binary_read_varuint(&decoder->reader, &count);
    if (status != SXML_STATUS_OK || count == 0) {
        return status;
    }
    if (count > SXML_PROGRAM_IR_MAX_ITEMS) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    void *annotations_memory = NULL;
    void *items_memory = NULL;
    status = sxml_allocator_allocate(
        decoder->allocator,
        (sxml_allocation_request){.byte_count = (size_t)count * sizeof(sxml_function_annotation),
                                  .alignment = alignof(sxml_function_annotation)},
        &annotations_memory);
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)count * sizeof(sxml_item *),
                                      .alignment = alignof(sxml_item *)},
            &items_memory);
    }
    sxml_function_annotation *annotations = (sxml_function_annotation *)annotations_memory;
    sxml_item **value_arrays = (sxml_item **)items_memory;
    if (status == SXML_STATUS_OK) {
        memset(annotations, 0, (size_t)count * sizeof(sxml_function_annotation));
        memset(value_arrays, 0, (size_t)count * sizeof(sxml_item *));
    }
    for (size_t annotation_index = 0;
         status == SXML_STATUS_OK && annotation_index < (size_t)count; annotation_index += 1U) {
        uint32_t name_id = 0;
        uint64_t value_count = 0;
        status = read_uint32_var(&decoder->reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(
                decoder, name_id, &annotations[annotation_index].annotation_name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varuint(&decoder->reader, &value_count);
        }
        if (status == SXML_STATUS_OK && value_count > SXML_PROGRAM_IR_MAX_ITEMS) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK && value_count > 0) {
            void *array_memory = NULL;
            status = sxml_allocator_allocate(
                decoder->allocator,
                (sxml_allocation_request){.byte_count = (size_t)value_count * sizeof(sxml_item),
                                          .alignment = alignof(sxml_item)},
                &array_memory);
            value_arrays[annotation_index] = (sxml_item *)array_memory;
            size_t decoded_values = 0;
            for (size_t value_index = 0;
                 status == SXML_STATUS_OK && value_index < (size_t)value_count; value_index += 1U) {
                status = sxml_program_decode_item(decoder,
                                                  &value_arrays[annotation_index][value_index]);
                if (status == SXML_STATUS_OK) {
                    decoded_values += 1U;
                }
            }
            annotations[annotation_index].annotation_values =
                (sxml_item_view){.items = value_arrays[annotation_index],
                                 .item_count = decoded_values};
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_ir_unit_add_function_annotations(
            unit,
            (sxml_function_annotation_view){.function_annotations = annotations,
                                            .function_annotation_count = (size_t)count},
            result);
    }
    if (value_arrays != NULL) {
        for (size_t annotation_index = 0; annotation_index < (size_t)count; annotation_index += 1U) {
            if (value_arrays[annotation_index] != NULL) {
                const size_t value_count =
                    annotations[annotation_index].annotation_values.item_count;
                for (size_t value_index = 0; value_index < value_count; value_index += 1U) {
                    sxml_item_release(value_arrays[annotation_index][value_index]);
                }
                sxml_allocator_release(decoder->allocator, value_arrays[annotation_index]);
            }
        }
        sxml_allocator_release(decoder->allocator, value_arrays);
    }
    sxml_allocator_release(decoder->allocator, annotations);
    return status;
}

sxml_status sxml_program_decode_ir_unit(sxml_program_decoder *decoder,
                                        const sxml_program_ir_decode_options *options,
                                        sxml_ir_unit **unit) {
    if (decoder == NULL || unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_byte_view source_name = {.bytes = NULL, .byte_count = 0};
    uint8_t unit_flags = 0;
    sxml_byte_view static_base_uri = {.bytes = NULL, .byte_count = 0};
    sxml_status status = sxml_binary_read_view(&decoder->reader, &source_name);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &unit_flags);
    }
    if (status == SXML_STATUS_OK && (unit_flags & 1U) != 0) {
        status = sxml_binary_read_view(&decoder->reader, &static_base_uri);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }

    sxml_ir_unit *new_unit = NULL;
    status = sxml_ir_unit_create(
        decoder->allocator,
        &(sxml_ir_unit_configuration){
            .allocator = decoder->allocator,
            .item_heap = decoder->processor->item_heap,
            .source_name = source_name,
            .evaluator_parts = options != NULL ? options->evaluator_parts : NULL},
        &new_unit);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    if ((unit_flags & 1U) != 0) {
        status = sxml_ir_unit_set_static_base_uri(new_unit, static_base_uri);
    }
    if (status == SXML_STATUS_OK && (unit_flags & 2U) != 0) {
        sxml_ir_unit_set_untrusted(new_unit);
    }
    if (status == SXML_STATUS_OK && (unit_flags & 4U) != 0) {
        sxml_ir_unit_set_reads_source_locations(new_unit);
    }

    /* Static context. */
    const static_context_decode_context context_decode = {.decoder = decoder, .options = options};
    if (status == SXML_STATUS_OK) {
        sxml_ir_static_context static_context;
        decoded_static_context_storage storage;
        status = decode_static_context(context_decode, &static_context, &storage);
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_set_static_context(new_unit, &static_context);
            release_static_context_storage(decoder->allocator, &storage);
        }
    }

    /* Modules. */
    uint64_t module_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &module_entries);
    }
    if (status == SXML_STATUS_OK && module_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    for (uint64_t module_index = 0; status == SXML_STATUS_OK && module_index < module_entries;
         module_index += 1U) {
        sxml_ir_module module;
        memset(&module, 0, sizeof(module));
        decoded_static_context_storage context_storage;
        memset(&context_storage, 0, sizeof(context_storage));
        sxml_namespace_binding *bindings_storage = NULL;
        uint8_t module_flags = 0;
        status = sxml_binary_read_view(&decoder->reader, &module.source_name);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &module.static_base_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &module_flags);
        }
        module.has_static_context = (module_flags & 1U) != 0;
        module.has_static_namespaces = (module_flags & 2U) != 0;
        if (status == SXML_STATUS_OK && module.has_static_context) {
            status = decode_static_context(context_decode, &module.static_context, &context_storage);
        }
        if (status == SXML_STATUS_OK && module.has_static_namespaces) {
            uint64_t binding_count = 0;
            status = sxml_binary_read_varuint(&decoder->reader, &binding_count);
            if (status == SXML_STATUS_OK && binding_count > SXML_PROGRAM_IR_MAX_ITEMS) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK && binding_count > 0) {
                void *memory = NULL;
                status = sxml_allocator_allocate(
                    decoder->allocator,
                    (sxml_allocation_request){.byte_count = (size_t)binding_count *
                                                            sizeof(sxml_namespace_binding),
                                              .alignment = alignof(sxml_namespace_binding)},
                    &memory);
                bindings_storage = (sxml_namespace_binding *)memory;
                for (size_t binding_index = 0;
                     status == SXML_STATUS_OK && binding_index < (size_t)binding_count;
                     binding_index += 1U) {
                    status = decode_namespace_binding(decoder, &bindings_storage[binding_index]);
                }
                if (status == SXML_STATUS_OK) {
                    module.static_namespaces = (sxml_namespace_binding_view){
                        .namespace_bindings = bindings_storage,
                        .namespace_binding_count = (size_t)binding_count};
                }
            }
        }
        if (status == SXML_STATUS_OK) {
            uint32_t added_number = 0;
            status = sxml_ir_unit_add_module(new_unit, &module, &added_number);
        }
        release_static_context_storage(decoder->allocator, &context_storage);
        sxml_allocator_release(decoder->allocator, bindings_storage);
    }

    /* Constants. */
    uint64_t constant_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &constant_entries);
    }
    if (status == SXML_STATUS_OK && constant_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    for (uint64_t constant_index = 0; status == SXML_STATUS_OK && constant_index < constant_entries;
         constant_index += 1U) {
        sxml_sequence sequence = sxml_sequence_empty();
        status = sxml_program_decode_sequence(decoder, &sequence);
        if (status == SXML_STATUS_OK) {
            sxml_ir_constant_index added = {.value = 0};
            status = sxml_ir_unit_add_constant(new_unit, sequence, &added);
            sxml_sequence_release(sequence);
        }
    }

    /* Atoms. */
    uint64_t atom_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &atom_entries);
    }
    if (status == SXML_STATUS_OK && atom_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && atom_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)atom_entries * sizeof(sxml_ir_atom),
                                      .alignment = alignof(sxml_ir_atom)},
            &memory);
        sxml_ir_atom *atoms = (sxml_ir_atom *)memory;
        for (size_t atom_index = 0; status == SXML_STATUS_OK && atom_index < (size_t)atom_entries;
             atom_index += 1U) {
            status = decode_atom(&decoder->reader, &atoms[atom_index]);
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_atom_list list = {0};
            status = sxml_ir_unit_add_atoms(
                new_unit,
                (sxml_ir_atom_view){.atoms = atoms, .atom_count = (size_t)atom_entries}, &list);
        }
        sxml_allocator_release(decoder->allocator, atoms);
    }

    /* Map entries. */
    uint64_t map_entry_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &map_entry_entries);
    }
    if (status == SXML_STATUS_OK && map_entry_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && map_entry_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)map_entry_entries *
                                                    sizeof(sxml_ir_map_entry),
                                      .alignment = alignof(sxml_ir_map_entry)},
            &memory);
        sxml_ir_map_entry *entries = (sxml_ir_map_entry *)memory;
        for (size_t entry_index = 0;
             status == SXML_STATUS_OK && entry_index < (size_t)map_entry_entries;
             entry_index += 1U) {
            status = decode_atom(&decoder->reader, &entries[entry_index].key);
            if (status == SXML_STATUS_OK) {
                status = decode_atom(&decoder->reader, &entries[entry_index].value);
            }
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_map_entry_list list = {0};
            status = sxml_ir_unit_add_map_entries(
                new_unit,
                (sxml_ir_map_entry_view){.map_entries = entries,
                                         .map_entry_count = (size_t)map_entry_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, entries);
    }

    /* Sort keys. */
    uint64_t sort_key_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &sort_key_entries);
    }
    if (status == SXML_STATUS_OK && sort_key_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && sort_key_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)sort_key_entries *
                                                    sizeof(sxml_ir_sort_key),
                                      .alignment = alignof(sxml_ir_sort_key)},
            &memory);
        sxml_ir_sort_key *keys = (sxml_ir_sort_key *)memory;
        for (size_t key_index = 0;
             status == SXML_STATUS_OK && key_index < (size_t)sort_key_entries; key_index += 1U) {
            uint8_t key_flags = 0;
            memset(&keys[key_index], 0, sizeof(keys[key_index]));
            status = read_uint32_var(&decoder->reader, &keys[key_index].key.value);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint8(&decoder->reader, &key_flags);
            }
            keys[key_index].direction = (key_flags & 1U) != 0 ? SXML_IR_SORT_DIRECTION_DESCENDING
                                                              : SXML_IR_SORT_DIRECTION_ASCENDING;
            keys[key_index].empty_order =
                (key_flags & 2U) != 0 ? SXML_IR_EMPTY_ORDER_GREATEST : SXML_IR_EMPTY_ORDER_LEAST;
            keys[key_index].is_composite = (key_flags & 4U) != 0;
            if (status == SXML_STATUS_OK) {
                status = decode_atom(&decoder->reader, &keys[key_index].collation);
            }
            if (status == SXML_STATUS_OK) {
                status = decode_atom(&decoder->reader, &keys[key_index].order);
            }
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_sort_key_list list = {0};
            status = sxml_ir_unit_add_sort_keys(
                new_unit,
                (sxml_ir_sort_key_view){.sort_keys = keys,
                                        .sort_key_count = (size_t)sort_key_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, keys);
    }

    /* Name tests. */
    uint64_t name_test_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &name_test_entries);
    }
    if (status == SXML_STATUS_OK && name_test_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && name_test_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)name_test_entries *
                                                    sizeof(sxml_name_test),
                                      .alignment = alignof(sxml_name_test)},
            &memory);
        sxml_name_test *tests = (sxml_name_test *)memory;
        for (size_t test_index = 0;
             status == SXML_STATUS_OK && test_index < (size_t)name_test_entries; test_index += 1U) {
            status = decode_name_test(decoder, &tests[test_index]);
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_name_test_list list = {0};
            status = sxml_ir_unit_add_name_tests(
                new_unit,
                (sxml_ir_name_test_view){.name_tests = tests,
                                         .name_test_count = (size_t)name_test_entries},
                &list);
            if (status == SXML_STATUS_INVALID_ARGUMENT) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
        }
        sxml_allocator_release(decoder->allocator, tests);
    }

    /* Catch clauses. */
    uint64_t catch_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &catch_entries);
    }
    if (status == SXML_STATUS_OK && catch_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && catch_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)catch_entries *
                                                    sizeof(sxml_ir_catch_clause),
                                      .alignment = alignof(sxml_ir_catch_clause)},
            &memory);
        sxml_ir_catch_clause *clauses = (sxml_ir_catch_clause *)memory;
        for (size_t clause_index = 0;
             status == SXML_STATUS_OK && clause_index < (size_t)catch_entries; clause_index += 1U) {
            status = read_uint32_var(&decoder->reader,
                                     &clauses[clause_index].error_tests.first_name_test_index);
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader,
                                         &clauses[clause_index].error_tests.name_test_count);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader,
                                         &clauses[clause_index].error_details.value);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader, &clauses[clause_index].handler.value);
            }
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_catch_clause_list list = {0};
            status = sxml_ir_unit_add_catch_clauses(
                new_unit,
                (sxml_ir_catch_clause_view){.catch_clauses = clauses,
                                            .catch_clause_count = (size_t)catch_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, clauses);
    }

    /* Merge streams. */
    uint64_t merge_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &merge_entries);
    }
    if (status == SXML_STATUS_OK && merge_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && merge_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)merge_entries *
                                                    sizeof(sxml_ir_merge_stream),
                                      .alignment = alignof(sxml_ir_merge_stream)},
            &memory);
        sxml_ir_merge_stream *streams = (sxml_ir_merge_stream *)memory;
        for (size_t merge_index = 0;
             status == SXML_STATUS_OK && merge_index < (size_t)merge_entries; merge_index += 1U) {
            status = decode_atom(&decoder->reader, &streams[merge_index].anchors);
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader, &streams[merge_index].stream.value);
            }
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_merge_stream_list list = {0};
            status = sxml_ir_unit_add_merge_streams(
                new_unit,
                (sxml_ir_merge_stream_view){.merge_streams = streams,
                                            .merge_stream_count = (size_t)merge_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, streams);
    }

    /* Namespace bindings + unit->static_namespaces slice. */
    uint64_t ns_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &ns_entries);
    }
    if (status == SXML_STATUS_OK && ns_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && ns_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)ns_entries *
                                                    sizeof(sxml_namespace_binding),
                                      .alignment = alignof(sxml_namespace_binding)},
            &memory);
        sxml_namespace_binding *bindings = (sxml_namespace_binding *)memory;
        for (size_t binding_index = 0;
             status == SXML_STATUS_OK && binding_index < (size_t)ns_entries; binding_index += 1U) {
            status = decode_namespace_binding(decoder, &bindings[binding_index]);
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_namespace_binding_list list = {0};
            status = sxml_ir_unit_add_namespace_bindings(
                new_unit,
                (sxml_namespace_binding_view){.namespace_bindings = bindings,
                                              .namespace_binding_count = (size_t)ns_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, bindings);
    }
    if (status == SXML_STATUS_OK) {
        sxml_ir_namespace_binding_list static_ns = {0};
        status = read_uint32_var(&decoder->reader, &static_ns.first_namespace_binding_index);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &static_ns.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK && static_ns.namespace_binding_count > 0) {
            status = sxml_ir_unit_set_static_namespaces_list(new_unit, static_ns);
            if (status == SXML_STATUS_INVALID_ARGUMENT) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
        }
    }

    /* Template rules. */
    uint64_t rule_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &rule_entries);
    }
    if (status == SXML_STATUS_OK && rule_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && rule_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)rule_entries *
                                                    sizeof(sxml_ir_template_rule),
                                      .alignment = alignof(sxml_ir_template_rule)},
            &memory);
        sxml_ir_template_rule *rules = (sxml_ir_template_rule *)memory;
        for (size_t rule_index = 0;
             status == SXML_STATUS_OK && rule_index < (size_t)rule_entries; rule_index += 1U) {
            status = read_uint32_var(&decoder->reader, &rules[rule_index].match_function.value);
            if (status == SXML_STATUS_OK) {
                status =
                    read_uint32_var(&decoder->reader, &rules[rule_index].template_function.value);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_double(&decoder->reader, &rules[rule_index].priority);
            }
            if (status == SXML_STATUS_OK) {
                status = read_int32_var(&decoder->reader, &rules[rule_index].import_precedence);
            }
            if (status == SXML_STATUS_OK) {
                status = read_int32_var(&decoder->reader,
                                        &rules[rule_index].lowest_imported_precedence);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader, &rules[rule_index].declaration_order);
            }
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_template_rule_list list = {0};
            status = sxml_ir_unit_add_template_rules(
                new_unit,
                (sxml_ir_template_rule_view){.template_rules = rules,
                                             .template_rule_count = (size_t)rule_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, rules);
    }

    /* Rule numbers. */
    uint64_t rule_number_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &rule_number_entries);
    }
    if (status == SXML_STATUS_OK && rule_number_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && rule_number_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)rule_number_entries * sizeof(uint32_t),
                                      .alignment = alignof(uint32_t)},
            &memory);
        uint32_t *numbers = (uint32_t *)memory;
        for (size_t number_index = 0;
             status == SXML_STATUS_OK && number_index < (size_t)rule_number_entries;
             number_index += 1U) {
            status = read_uint32_var(&decoder->reader, &numbers[number_index]);
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_rule_number_list list = {0};
            status = sxml_ir_unit_add_rule_numbers(
                new_unit,
                (sxml_ir_rule_number_view){.rule_numbers = numbers,
                                           .rule_number_count = (size_t)rule_number_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, numbers);
    }

    /* Rule buckets. */
    uint64_t bucket_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &bucket_entries);
    }
    if (status == SXML_STATUS_OK && bucket_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && bucket_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)bucket_entries *
                                                    sizeof(sxml_ir_rule_bucket),
                                      .alignment = alignof(sxml_ir_rule_bucket)},
            &memory);
        sxml_ir_rule_bucket *buckets = (sxml_ir_rule_bucket *)memory;
        for (size_t bucket_index = 0;
             status == SXML_STATUS_OK && bucket_index < (size_t)bucket_entries;
             bucket_index += 1U) {
            uint8_t category_byte = 0;
            uint32_t name_id = 0;
            status = sxml_binary_read_uint8(&decoder->reader, &category_byte);
            if (status == SXML_STATUS_OK && category_byte >= (uint8_t)SXML_IR_ITEM_CATEGORY_COUNT) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            if (status == SXML_STATUS_OK) {
                buckets[bucket_index].item_category = (sxml_ir_item_category)category_byte;
                status = read_uint32_var(&decoder->reader, &name_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_name(decoder, name_id,
                                                           &buckets[bucket_index].node_name);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader,
                                         &buckets[bucket_index].rules.first_rule_number_index);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader,
                                         &buckets[bucket_index].rules.rule_number_count);
            }
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_rule_bucket_list list = {0};
            status = sxml_ir_unit_add_rule_buckets(
                new_unit,
                (sxml_ir_rule_bucket_view){.rule_buckets = buckets,
                                           .rule_bucket_count = (size_t)bucket_entries},
                &list);
        }
        sxml_allocator_release(decoder->allocator, buckets);
    }

    /* Modes. */
    uint64_t mode_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &mode_entries);
    }
    if (status == SXML_STATUS_OK && mode_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && mode_entries > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            decoder->allocator,
            (sxml_allocation_request){.byte_count = (size_t)mode_entries * sizeof(sxml_ir_mode),
                                      .alignment = alignof(sxml_ir_mode)},
            &memory);
        sxml_ir_mode *modes = (sxml_ir_mode *)memory;
        for (size_t mode_index = 0; status == SXML_STATUS_OK && mode_index < (size_t)mode_entries;
             mode_index += 1U) {
            uint32_t name_id = 0;
            uint8_t built_in_byte = 0;
            uint8_t fails_byte = 0;
            memset(&modes[mode_index], 0, sizeof(modes[mode_index]));
            status = read_uint32_var(&decoder->reader, &name_id);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_name(decoder, name_id,
                                                           &modes[mode_index].mode_name);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(
                    &decoder->reader, &modes[mode_index].template_rules.first_template_rule_index);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader,
                                         &modes[mode_index].template_rules.template_rule_count);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader,
                                         &modes[mode_index].rule_buckets.first_rule_bucket_index);
            }
            if (status == SXML_STATUS_OK) {
                status = read_uint32_var(&decoder->reader,
                                         &modes[mode_index].rule_buckets.rule_bucket_count);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint8(&decoder->reader, &built_in_byte);
            }
            if (status == SXML_STATUS_OK && built_in_byte > (uint8_t)SXML_IR_BUILT_IN_RULE_FAIL) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
            modes[mode_index].built_in_rule = (sxml_ir_built_in_rule)built_in_byte;
            if (status == SXML_STATUS_OK) {
                status =
                    read_uint32_var(&decoder->reader, &modes[mode_index].built_in_template.value);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint8(&decoder->reader, &fails_byte);
            }
            modes[mode_index].fails_on_multiple_match = fails_byte != 0;
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_mode_index first_mode = {.value = 0};
            status = sxml_ir_unit_add_modes(
                new_unit, (sxml_ir_mode_view){.modes = modes, .mode_count = (size_t)mode_entries},
                &first_mode);
        }
        sxml_allocator_release(decoder->allocator, modes);
    }

    /* Globals. */
    uint64_t global_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &global_entries);
    }
    if (status == SXML_STATUS_OK && global_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    for (uint64_t global_index = 0; status == SXML_STATUS_OK && global_index < global_entries;
         global_index += 1U) {
        sxml_ir_global_variable global;
        memset(&global, 0, sizeof(global));
        uint32_t name_id = 0;
        uint8_t global_flags = 0;
        status = read_uint32_var(&decoder->reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(decoder, name_id, &global.variable_name);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_sequence_type(decoder, &global.declared_type);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &global.initializer.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &global_flags);
        }
        global.is_external = (global_flags & 1U) != 0;
        global.is_stylesheet_parameter = (global_flags & 2U) != 0;
        if (status == SXML_STATUS_OK) {
            sxml_ir_global_index added = {.value = 0};
            status = sxml_ir_unit_add_global_variable(new_unit, &global, &added);
        }
    }

    /* Functions. */
    uint64_t function_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &function_entries);
    }
    if (status == SXML_STATUS_OK && function_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    for (uint64_t function_index = 0; status == SXML_STATUS_OK && function_index < function_entries;
         function_index += 1U) {
        sxml_ir_function function;
        memset(&function, 0, sizeof(function));
        uint32_t name_id = 0;
        uint32_t signature_id = 0;
        uint8_t private_byte = 0;
        status = read_uint32_var(&decoder->reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &signature_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(decoder, name_id, &function.function_name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, signature_id, &function.signature);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &function.parameter_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader,
                                     &function.captured_variables.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &function.captured_variables.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &function.defining_function.value);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &function.slot_count);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_focus(&decoder->reader, &function.focus);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &function.body.value);
        }
        if (status == SXML_STATUS_OK) {
            status = decode_source_span(&decoder->reader, &function.source_span);
        }
        if (status == SXML_STATUS_OK) {
            status = read_uint32_var(&decoder->reader, &function.module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &private_byte);
        }
        function.is_private = private_byte != 0;
        if (status == SXML_STATUS_OK) {
            status =
                decode_function_annotations(decoder, new_unit, &function.function_annotations);
        }
        if (status == SXML_STATUS_OK) {
            sxml_ir_function_index added = {.value = 0};
            status = sxml_ir_unit_add_function(new_unit, &function, &added);
        }
    }

    /* Expressions. */
    uint64_t expression_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &expression_entries);
    }
    if (status == SXML_STATUS_OK && expression_entries > SXML_PROGRAM_IR_MAX_ITEMS) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    for (uint64_t expression_index = 0;
         status == SXML_STATUS_OK && expression_index < expression_entries;
         expression_index += 1U) {
        sxml_ir_expression expression;
        status = decode_expression(decoder, new_unit, &expression);
        if (status == SXML_STATUS_OK) {
            sxml_ir_expression_index added = {.value = 0};
            status = sxml_ir_unit_add_expression(new_unit, &expression, &added);
        }
    }

    /* Post-relocation rule-bucket sort + named-dispatch check + IR verifier. */
    if (status == SXML_STATUS_OK) {
        status = sort_mode_rule_buckets(new_unit);
    }
    if (status == SXML_STATUS_OK) {
        status = validate_named_dispatches(new_unit);
    }
    if (status == SXML_STATUS_OK) {
        sxml_diagnostic diagnostic;
        memset(&diagnostic, 0, sizeof(diagnostic));
        status = sxml_ir_verify(&(sxml_ir_pass_request){
            .unit = new_unit,
            .type_registry = decoder->processor->type_registry,
            .diagnostic = &diagnostic});
        if (status == SXML_STATUS_INVALID_ARGUMENT) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
    }
    if (status == SXML_STATUS_OK) {
        sxml_ir_unit_seal(new_unit);
        status = sxml_ir_compile_register_plan(new_unit);
    }
    if (status != SXML_STATUS_OK) {
        sxml_ir_unit_release(new_unit);
        return status;
    }
    *unit = new_unit;
    return SXML_STATUS_OK;
}

