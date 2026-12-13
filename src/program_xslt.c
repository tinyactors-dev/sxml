#include "program_internal.h"

#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "evaluator_machine_internal.h"
#include "processor_internal.h"
#include "xslt_output_internal.h"

/*
 * Precompiled XSLT stylesheet save/load (docs/BYTECODE.md, Task 4).
 * Kept in its own translation unit so linking XPath or XQuery never pulls
 * in XSLT (D227).
 */

enum {
    SXML_PROGRAM_XSLT_MAX_ENTRIES = 1000000U,
};

static sxml_status read_xslt_uint32(sxml_binary_reader *reader, uint32_t *value) {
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

static bool function_index_is_valid(const sxml_ir_unit *unit, sxml_ir_function_index index) {
    return index.value < unit->function_count;
}

static sxml_status encode_mode_entry(sxml_program_encoder *encoder,
                                     const sxml_xslt_invocation_mode_entry *entry) {
    uint32_t name_id = 0;
    sxml_status status = sxml_program_encoder_intern_name(encoder, entry->mode_name, &name_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, name_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, entry->focused_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, entry->selection_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, entry->streamed_source_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, entry->streamed_result_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, entry->streams_source ? 1U : 0U);
    }
    return status;
}

static sxml_status decode_mode_entry(sxml_program_decoder *decoder, const sxml_ir_unit *unit,
                                     sxml_xslt_invocation_mode_entry *entry) {
    memset(entry, 0, sizeof(*entry));
    uint32_t name_id = 0;
    uint8_t streams_byte = 0;
    sxml_status status = read_xslt_uint32(&decoder->reader, &name_id);
    if (status == SXML_STATUS_OK) {
        status = sxml_program_decoder_resolve_name(decoder, name_id, &entry->mode_name);
    }
    if (status == SXML_STATUS_OK) {
        status = read_xslt_uint32(&decoder->reader, &entry->focused_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = read_xslt_uint32(&decoder->reader, &entry->selection_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = read_xslt_uint32(&decoder->reader, &entry->streamed_source_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = read_xslt_uint32(&decoder->reader, &entry->streamed_result_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &streams_byte);
    }
    entry->streams_source = streams_byte != 0;
    if (status == SXML_STATUS_OK &&
        (!function_index_is_valid(unit, entry->focused_entry) ||
         !function_index_is_valid(unit, entry->selection_entry) ||
         !function_index_is_valid(unit, entry->streamed_source_entry) ||
         !function_index_is_valid(unit, entry->streamed_result_entry))) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    return status;
}

static sxml_status encode_manifest(sxml_program_encoder *encoder,
                                   const sxml_xslt_invocation_manifest *manifest) {
    sxml_status status = encode_mode_entry(encoder, &manifest->default_mode);
    if (status == SXML_STATUS_OK) {
        status = encode_mode_entry(encoder, &manifest->unnamed_mode);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, manifest->named_mode_count);
    }
    for (size_t mode_index = 0; status == SXML_STATUS_OK && mode_index < manifest->named_mode_count;
         mode_index += 1U) {
        status = encode_mode_entry(encoder, &manifest->named_modes[mode_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, manifest->template_count);
    }
    for (size_t template_index = 0;
         status == SXML_STATUS_OK && template_index < manifest->template_count;
         template_index += 1U) {
        const sxml_xslt_invocation_template_entry entry = manifest->templates[template_index];
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(encoder, entry.template_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry.entry_function.value);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, manifest->function_count);
    }
    for (size_t function_index = 0;
         status == SXML_STATUS_OK && function_index < manifest->function_count;
         function_index += 1U) {
        const sxml_xslt_invocation_function_entry entry = manifest->functions[function_index];
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(encoder, entry.function_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry.arity);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry.entry_function.value);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, manifest->unknown_template_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, manifest->unknown_mode_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, manifest->unknown_function_entry.value);
    }
    return status;
}

static sxml_status decode_manifest(sxml_program_decoder *decoder, const sxml_ir_unit *unit,
                                   sxml_xslt_invocation_manifest *manifest) {
    memset(manifest, 0, sizeof(*manifest));
    manifest->allocator = decoder->processor->allocator;
    sxml_status status = decode_mode_entry(decoder, unit, &manifest->default_mode);
    if (status == SXML_STATUS_OK) {
        status = decode_mode_entry(decoder, unit, &manifest->unnamed_mode);
    }

    uint64_t named_mode_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &named_mode_count);
    }
    if (status == SXML_STATUS_OK && named_mode_count > SXML_PROGRAM_XSLT_MAX_ENTRIES) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && named_mode_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            manifest->allocator,
            (sxml_allocation_request){.byte_count = (size_t)named_mode_count *
                                                    sizeof(sxml_xslt_invocation_mode_entry),
                                      .alignment = alignof(sxml_xslt_invocation_mode_entry)},
            &memory);
        manifest->named_modes = (sxml_xslt_invocation_mode_entry *)memory;
        manifest->named_mode_count = status == SXML_STATUS_OK ? (size_t)named_mode_count : 0;
        for (size_t mode_index = 0;
             status == SXML_STATUS_OK && mode_index < manifest->named_mode_count; mode_index += 1U) {
            status = decode_mode_entry(decoder, unit, &manifest->named_modes[mode_index]);
        }
    }

    uint64_t template_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &template_count);
    }
    if (status == SXML_STATUS_OK && template_count > SXML_PROGRAM_XSLT_MAX_ENTRIES) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && template_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            manifest->allocator,
            (sxml_allocation_request){.byte_count = (size_t)template_count *
                                                    sizeof(sxml_xslt_invocation_template_entry),
                                      .alignment = alignof(sxml_xslt_invocation_template_entry)},
            &memory);
        manifest->templates = (sxml_xslt_invocation_template_entry *)memory;
        manifest->template_count = status == SXML_STATUS_OK ? (size_t)template_count : 0;
        for (size_t template_index = 0;
             status == SXML_STATUS_OK && template_index < manifest->template_count;
             template_index += 1U) {
            uint32_t name_id = 0;
            status = read_xslt_uint32(&decoder->reader, &name_id);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_name(
                    decoder, name_id, &manifest->templates[template_index].template_name);
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(
                    &decoder->reader, &manifest->templates[template_index].entry_function.value);
            }
            if (status == SXML_STATUS_OK &&
                !function_index_is_valid(unit, manifest->templates[template_index].entry_function)) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
        }
    }

    uint64_t function_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &function_count);
    }
    if (status == SXML_STATUS_OK && function_count > SXML_PROGRAM_XSLT_MAX_ENTRIES) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && function_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            manifest->allocator,
            (sxml_allocation_request){.byte_count = (size_t)function_count *
                                                    sizeof(sxml_xslt_invocation_function_entry),
                                      .alignment = alignof(sxml_xslt_invocation_function_entry)},
            &memory);
        manifest->functions = (sxml_xslt_invocation_function_entry *)memory;
        manifest->function_count = status == SXML_STATUS_OK ? (size_t)function_count : 0;
        for (size_t function_index = 0;
             status == SXML_STATUS_OK && function_index < manifest->function_count;
             function_index += 1U) {
            uint32_t name_id = 0;
            status = read_xslt_uint32(&decoder->reader, &name_id);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_name(
                    decoder, name_id, &manifest->functions[function_index].function_name);
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(&decoder->reader,
                                          &manifest->functions[function_index].arity);
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(
                    &decoder->reader, &manifest->functions[function_index].entry_function.value);
            }
            if (status == SXML_STATUS_OK &&
                !function_index_is_valid(unit, manifest->functions[function_index].entry_function)) {
                status = SXML_STATUS_MALFORMED_INPUT;
            }
        }
    }

    if (status == SXML_STATUS_OK) {
        status = read_xslt_uint32(&decoder->reader, &manifest->unknown_template_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = read_xslt_uint32(&decoder->reader, &manifest->unknown_mode_entry.value);
    }
    if (status == SXML_STATUS_OK) {
        status = read_xslt_uint32(&decoder->reader, &manifest->unknown_function_entry.value);
    }
    if (status == SXML_STATUS_OK &&
        (!function_index_is_valid(unit, manifest->unknown_template_entry) ||
         !function_index_is_valid(unit, manifest->unknown_mode_entry) ||
         !function_index_is_valid(unit, manifest->unknown_function_entry))) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status != SXML_STATUS_OK) {
        sxml_xslt_invocation_manifest_release(manifest);
    }
    return status;
}

static sxml_status encode_whitespace_rules(sxml_program_encoder *encoder,
                                           const sxml_xslt_whitespace_rules *rules) {
    const uint8_t flags = (uint8_t)((rules->strips_whitespace ? 1U : 0U) |
                                    (rules->strips_type_annotations ? 2U : 0U));
    sxml_status status = sxml_binary_write_uint8(&encoder->body, flags);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, rules->rule_count);
    }
    for (size_t rule_index = 0; status == SXML_STATUS_OK && rule_index < rules->rule_count;
         rule_index += 1U) {
        const sxml_xslt_whitespace_rule rule = rules->rules[rule_index];
        uint32_t name_id = 0;
        uint32_t uri_id = 0;
        status = sxml_program_encoder_intern_name(encoder, rule.name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_uri(encoder, rule.namespace_uri, &uri_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)rule.kind);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, uri_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, rule.package_module);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, rule.preserves ? 1U : 0U);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, rule.import_precedence);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, rule.priority_rank);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, rule.rule_order);
        }
    }
    return status;
}

static sxml_status decode_whitespace_rules(sxml_program_decoder *decoder,
                                           sxml_xslt_whitespace_rules *rules) {
    memset(rules, 0, sizeof(*rules));
    rules->allocator = decoder->processor->allocator;
    uint8_t flags = 0;
    uint64_t rule_count = 0;
    sxml_status status = sxml_binary_read_uint8(&decoder->reader, &flags);
    rules->strips_whitespace = (flags & 1U) != 0;
    rules->strips_type_annotations = (flags & 2U) != 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_varuint(&decoder->reader, &rule_count);
    }
    if (status == SXML_STATUS_OK && rule_count > SXML_PROGRAM_XSLT_MAX_ENTRIES) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && rule_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            rules->allocator,
            (sxml_allocation_request){.byte_count = (size_t)rule_count *
                                                    sizeof(sxml_xslt_whitespace_rule),
                                      .alignment = alignof(sxml_xslt_whitespace_rule)},
            &memory);
        rules->rules = (sxml_xslt_whitespace_rule *)memory;
        rules->rule_count = status == SXML_STATUS_OK ? (size_t)rule_count : 0;
        for (size_t rule_index = 0; status == SXML_STATUS_OK && rule_index < rules->rule_count;
             rule_index += 1U) {
            sxml_xslt_whitespace_rule *rule = &rules->rules[rule_index];
            uint8_t kind_byte = 0;
            uint32_t name_id = 0;
            uint32_t uri_id = 0;
            uint8_t preserves_byte = 0;
            memset(rule, 0, sizeof(*rule));
            status = sxml_binary_read_uint8(&decoder->reader, &kind_byte);
            if (status == SXML_STATUS_OK &&
                kind_byte > (uint8_t)SXML_XSLT_WHITESPACE_RULE_LOCAL_NAME_WILDCARD) {
                status = SXML_STATUS_MALFORMED_INPUT;
            } else if (status == SXML_STATUS_OK) {
                rule->kind = (sxml_xslt_whitespace_rule_kind)kind_byte;
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(&decoder->reader, &name_id);
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(&decoder->reader, &uri_id);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_name(decoder, name_id, &rule->name);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_program_decoder_resolve_uri(decoder, uri_id, &rule->namespace_uri);
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(&decoder->reader, &rule->package_module);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint8(&decoder->reader, &preserves_byte);
            }
            rule->preserves = preserves_byte != 0;
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(&decoder->reader, &rule->import_precedence);
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(&decoder->reader, &rule->priority_rank);
            }
            if (status == SXML_STATUS_OK) {
                status = read_xslt_uint32(&decoder->reader, &rule->rule_order);
            }
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_xslt_whitespace_rules_release(rules);
    }
    return status;
}

static void release_static_parameters(sxml_allocator allocator, sxml_variable_binding *parameters,
                                      size_t count) {
    if (parameters == NULL) {
        return;
    }
    for (size_t param_index = 0; param_index < count; param_index += 1U) {
        sxml_sequence_release(parameters[param_index].value);
    }
    sxml_allocator_release(allocator, parameters);
}

sxml_program_view sxml_xslt_stylesheet_program(const sxml_xslt_stylesheet *stylesheet) {
    if (stylesheet == NULL) {
        return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_NONE, .internal_unit = NULL};
    }
    sxml_xslt_stylesheet_snapshot snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    sxml_xslt_stylesheet_get_snapshot(stylesheet, &snapshot);
    return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_XSLT,
                               .internal_unit = snapshot.unit};
}

sxml_status sxml_program_encode_xslt_body(sxml_program_encoder *encoder,
                                          const sxml_xslt_stylesheet_snapshot *snapshot) {
    if (encoder == NULL || snapshot == NULL || snapshot->unit == NULL ||
        snapshot->manifest == NULL || snapshot->outputs == NULL ||
        snapshot->whitespace_rules == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = sxml_program_encode_ir_unit(encoder, snapshot->unit);
    if (status == SXML_STATUS_OK) {
        status =
            sxml_binary_write_uint8(&encoder->body, snapshot->prefers_xml_for_xhtml ? 1U : 0U);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_manifest(encoder, snapshot->manifest);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_whitespace_rules(encoder, snapshot->whitespace_rules);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, snapshot->static_parameter_count);
    }
    for (size_t parameter_index = 0;
         status == SXML_STATUS_OK && parameter_index < snapshot->static_parameter_count;
         parameter_index += 1U) {
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(
            encoder, snapshot->static_parameters[parameter_index].variable_name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_sequence(
                encoder, snapshot->static_parameters[parameter_index].value);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xslt_outputs_encode(encoder, snapshot->outputs);
    }
    return status;
}

void sxml_program_release_loaded_xslt(sxml_allocator allocator,
                                      sxml_xslt_loaded_stylesheet *loaded) {
    if (loaded == NULL) {
        return;
    }
    sxml_ir_unit_release(loaded->unit);
    sxml_xslt_invocation_manifest_release(&loaded->manifest);
    sxml_xslt_whitespace_rules_release(&loaded->whitespace_rules);
    release_static_parameters(allocator, loaded->static_parameters, loaded->static_parameter_count);
    sxml_xslt_stylesheet_outputs_destroy(loaded->outputs);
    memset(loaded, 0, sizeof(*loaded));
}

sxml_status sxml_program_decode_xslt_body(sxml_program_decoder *decoder,
                                          sxml_xslt_loaded_stylesheet *loaded) {
    if (decoder == NULL || loaded == NULL || decoder->processor == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = decoder->processor;
    memset(loaded, 0, sizeof(*loaded));
    loaded->processor = processor;
    uint8_t prefers_xml_byte = 0;
    size_t decoded_parameter_count = 0;

    sxml_status status = sxml_program_decode_ir_unit(
        decoder,
        &(sxml_program_ir_decode_options){
            .evaluator_parts = sxml_evaluator_xslt_parts(),
            .get_builtin_schema = sxml_processor_get_builtin_schema,
            .get_function_namespace_schema = sxml_processor_get_function_namespace_schema},
        &loaded->unit);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &prefers_xml_byte);
    }
    loaded->prefers_xml_for_xhtml = prefers_xml_byte != 0;
    if (status == SXML_STATUS_OK) {
        status = decode_manifest(decoder, loaded->unit, &loaded->manifest);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_whitespace_rules(decoder, &loaded->whitespace_rules);
    }
    if (status == SXML_STATUS_OK) {
        uint64_t parameter_count = 0;
        status = sxml_binary_read_varuint(&decoder->reader, &parameter_count);
        if (status == SXML_STATUS_OK && parameter_count > SXML_PROGRAM_XSLT_MAX_ENTRIES) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        if (status == SXML_STATUS_OK && parameter_count > 0) {
            void *memory = NULL;
            status = sxml_allocator_allocate(
                processor->allocator,
                (sxml_allocation_request){.byte_count = (size_t)parameter_count *
                                                        sizeof(sxml_variable_binding),
                                          .alignment = alignof(sxml_variable_binding)},
                &memory);
            loaded->static_parameters = (sxml_variable_binding *)memory;
            for (size_t parameter_index = 0;
                 status == SXML_STATUS_OK && parameter_index < (size_t)parameter_count;
                 parameter_index += 1U) {
                uint32_t name_id = 0;
                status = read_xslt_uint32(&decoder->reader, &name_id);
                if (status == SXML_STATUS_OK) {
                    status = sxml_program_decoder_resolve_name(
                        decoder, name_id, &loaded->static_parameters[parameter_index].variable_name);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_program_decode_sequence(
                        decoder, &loaded->static_parameters[parameter_index].value);
                }
                if (status == SXML_STATUS_OK) {
                    decoded_parameter_count += 1U;
                }
            }
            loaded->static_parameter_count = decoded_parameter_count;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xslt_outputs_decode(decoder, &loaded->outputs);
    }
    if (status != SXML_STATUS_OK) {
        sxml_program_release_loaded_xslt(processor->allocator, loaded);
    }
    return status;
}

sxml_status sxml_xslt_stylesheet_save(const sxml_xslt_stylesheet *stylesheet,
                                      sxml_output_stream output_stream) {
    if (stylesheet == NULL || output_stream.operations == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_xslt_stylesheet_snapshot snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    sxml_xslt_stylesheet_get_snapshot(stylesheet, &snapshot);
    if (snapshot.processor == NULL || snapshot.unit == NULL || snapshot.manifest == NULL ||
        snapshot.outputs == NULL || snapshot.whitespace_rules == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_program_encoder encoder;
    sxml_program_encoder_initialize(
        &encoder, &(sxml_program_encoder_configuration){
                      .allocator = snapshot.processor->allocator,
                      .processor = snapshot.processor,
                      .symbol_table = sxml_native_symbols_xslt(),
                      .language = SXML_PROGRAM_LANGUAGE_XSLT});
    sxml_status status = sxml_program_encode_xslt_body(&encoder, &snapshot);
    if (status == SXML_STATUS_OK) {
        const uint16_t flags =
            (uint16_t)((snapshot.unit->is_untrusted ? SXML_PROGRAM_FLAG_UNTRUSTED : 0U) |
                       (snapshot.unit->reads_source_locations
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

sxml_status sxml_xslt_stylesheet_load(sxml_allocator allocator,
                                      const sxml_program_load_request *request,
                                      sxml_xslt_stylesheet **stylesheet) {
    if (request == NULL || request->processor == NULL || stylesheet == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = request->processor;
    sxml_program_decoder decoder;
    sxml_status status = sxml_program_decoder_start(
        &decoder, &(sxml_program_decoder_configuration){
                      .allocator = processor->allocator,
                      .processor = processor,
                      .symbol_table = sxml_native_symbols_xslt(),
                      .expected_language = SXML_PROGRAM_LANGUAGE_XSLT,
                      .image_bytes = request->image_bytes});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (decoder.header.code_format != SXML_PROGRAM_CODE_FORMAT_BYTECODE) {
        sxml_program_decoder_release(&decoder);
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    sxml_xslt_loaded_stylesheet loaded;
    memset(&loaded, 0, sizeof(loaded));
    status = sxml_program_decode_xslt_body(&decoder, &loaded);
    if (status == SXML_STATUS_OK && decoder.reader.offset != decoder.reader.byte_count) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xslt_stylesheet_create_from_loaded(allocator, &loaded, stylesheet);
    }
    if (status != SXML_STATUS_OK) {
        sxml_program_release_loaded_xslt(processor->allocator, &loaded);
    }
    sxml_program_decoder_release(&decoder);
    return status;
}
