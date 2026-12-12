/*
 * Host shim for multi-language SXML application bundles (bindings/host/sxml_host.h,
 * include/sxml/bundle.h, docs/BUNDLES.md).
 */
#include "sxml_host_internal.h"

#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct sxml_host_bundle {
    sxml_allocator allocator;
    /* Owned copy of uncompressed .tar archive bytes so zero-copy payload views
       stay valid after the caller drops its input buffer; NULL for .tar.gz or
       inspect-only bundles. */
    uint8_t *owned_archive;
    sxml_bundle *bundle;
};

uint32_t sxml_host_bundle_open(const sxml_byte_view *archive,
                               const sxml_host_bundle_open_options *options,
                               sxml_host_bundle **out_bundle) {
    if (archive == NULL || out_bundle == NULL ||
        (archive->bytes == NULL && archive->byte_count > 0U)) {
        return (uint32_t)SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_bundle = NULL;
    const sxml_allocator allocator = sxml_default_allocator();
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_host_bundle),
                                  .alignment = alignof(sxml_host_bundle)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return (uint32_t)status;
    }
    sxml_host_bundle *handle = memory;
    memset(handle, 0, sizeof *handle);
    handle->allocator = allocator;

    const bool inspect_only = options != NULL && options->inspect_only != 0U;
    const bool is_gzip = archive->byte_count >= 2U && archive->bytes[0] == 0x1FU &&
                         archive->bytes[1] == 0x8BU;
    sxml_byte_view source_bytes = *archive;
    if (!inspect_only && !is_gzip && archive->byte_count > 0U) {
        void *copy_memory = NULL;
        status = sxml_allocator_allocate(
            allocator, (sxml_allocation_request){.byte_count = archive->byte_count, .alignment = 1U},
            &copy_memory);
        if (status != SXML_STATUS_OK) {
            sxml_allocator_release(allocator, handle);
            return (uint32_t)status;
        }
        memcpy(copy_memory, archive->bytes, archive->byte_count);
        handle->owned_archive = copy_memory;
        source_bytes =
            (sxml_byte_view){.bytes = handle->owned_archive, .byte_count = archive->byte_count};
    }

    const sxml_bundle_open_request open_request = {
        .allocator = allocator,
        .bytes = source_bytes,
        .maximum_uncompressed_byte_count =
            options != NULL ? (size_t)options->maximum_uncompressed_byte_count : 0U,
    };
    status = inspect_only ? sxml_bundle_inspect(&open_request, &handle->bundle)
                          : sxml_bundle_open(&open_request, &handle->bundle);
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, handle->owned_archive);
        sxml_allocator_release(allocator, handle);
        return (uint32_t)status;
    }
    *out_bundle = handle;
    return (uint32_t)SXML_STATUS_OK;
}

void sxml_host_bundle_destroy(sxml_host_bundle *bundle) {
    if (bundle == NULL) {
        return;
    }
    const sxml_allocator allocator = bundle->allocator;
    sxml_bundle_destroy(bundle->bundle);
    sxml_allocator_release(allocator, bundle->owned_archive);
    sxml_allocator_release(allocator, bundle);
}

uint32_t sxml_host_bundle_get_info(const sxml_host_bundle *bundle, sxml_host_bundle_info *info) {
    if (bundle == NULL || info == NULL) {
        return (uint32_t)SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_bundle_info raw = {0};
    const sxml_status status = sxml_bundle_get_info(bundle->bundle, &raw);
    if (status != SXML_STATUS_OK) {
        return (uint32_t)status;
    }
    *info = (sxml_host_bundle_info){
        .name = raw.name,
        .base_uri = raw.base_uri,
        .entrypoint_uri = raw.entrypoint_uri,
        .entrypoint_language = (uint32_t)raw.entrypoint_language,
        .required_optional_features_mask = raw.required_optional_features_mask,
        .format_version = raw.format_version,
        .entry_count = (uint32_t)raw.entry_count,
        .is_compressed = raw.is_compressed,
    };
    return (uint32_t)SXML_STATUS_OK;
}

uint32_t sxml_host_bundle_get_entry(const sxml_host_bundle *bundle, uint32_t entry_index,
                                    sxml_host_bundle_entry_info *entry) {
    if (bundle == NULL || entry == NULL) {
        return (uint32_t)SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_bundle_entry_info raw = {0};
    const sxml_status status = sxml_bundle_get_entry(bundle->bundle, (size_t)entry_index, &raw);
    if (status != SXML_STATUS_OK) {
        return (uint32_t)status;
    }
    *entry = (sxml_host_bundle_entry_info){
        .path = raw.path,
        .uri = raw.uri,
        .media_type = raw.media_type,
        .phase = raw.phase,
        .kind = (uint32_t)raw.kind,
        .encoding = (uint32_t)raw.encoding,
        .byte_count = (uint32_t)raw.byte_count,
        .is_loaded = raw.is_loaded,
    };
    return (uint32_t)SXML_STATUS_OK;
}

uint32_t sxml_host_bundle_find_uri(const sxml_host_bundle *bundle, const sxml_byte_view *uri,
                                   uint32_t *entry_index) {
    if (bundle == NULL || uri == NULL || entry_index == NULL) {
        return (uint32_t)SXML_STATUS_INVALID_ARGUMENT;
    }
    size_t found = 0;
    const sxml_status status = sxml_bundle_find_uri(bundle->bundle, *uri, &found);
    if (status != SXML_STATUS_OK) {
        return (uint32_t)status;
    }
    *entry_index = (uint32_t)found;
    return (uint32_t)SXML_STATUS_OK;
}

uint32_t sxml_host_bundle_read_entry(const sxml_host_bundle *bundle, uint32_t entry_index,
                                     sxml_byte_view *bytes) {
    if (bundle == NULL || bytes == NULL) {
        return (uint32_t)SXML_STATUS_INVALID_ARGUMENT;
    }
    return (uint32_t)sxml_bundle_read_entry(bundle->bundle, (size_t)entry_index, bytes);
}

uint32_t sxml_host_processor_mount_bundle(sxml_host_processor *processor,
                                          const sxml_host_bundle *bundle) {
    if (processor == NULL) {
        return (uint32_t)SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_bundle_resolver_destroy(processor->bundle_resolver);
    processor->bundle_resolver = NULL;
    if (bundle == NULL) {
        return (uint32_t)SXML_STATUS_OK;
    }
    const sxml_status status = sxml_bundle_resolver_create(
        &(sxml_bundle_resolver_configuration){.allocator = processor->allocator,
                                              .bundle = bundle->bundle},
        &processor->bundle_resolver);
    if (status != SXML_STATUS_OK) {
        sxml_host_fail(processor, status);
    }
    return (uint32_t)status;
}

static void sxml_host_bundle_fail_with_message(sxml_host_processor *processor,
                                               sxml_status status,
                                               sxml_byte_view message) {
    processor->error_record.diagnostic.description = message;
    sxml_host_fail(processor, status);
}

static bool sxml_host_byte_views_equal(sxml_byte_view left, sxml_byte_view right) {
    return left.byte_count == right.byte_count &&
           (left.byte_count == 0U || memcmp(left.bytes, right.bytes, left.byte_count) == 0);
}

static bool sxml_host_binding_matches_variable(sxml_host_name binding_name,
                                               sxml_host_variable variable) {
    return sxml_host_byte_views_equal(binding_name.namespace_uri, variable.namespace_uri) &&
           sxml_host_byte_views_equal(binding_name.local_name, variable.local_name);
}

static void sxml_host_bundle_release_side_results(sxml_host_side_result_list list) {
    for (size_t index = 0; index < list.side_result_count; index += 1U) {
        sxml_host_value_release(list.side_results[index].first_value);
        sxml_host_value_release(list.side_results[index].second_value);
    }
}

static sxml_program_language sxml_host_bundle_language_for_entry(
    const sxml_host_bundle_info *bundle_info, const sxml_host_bundle_entry_info *entry_info,
    bool uses_default_entrypoint) {
    if (uses_default_entrypoint &&
        bundle_info->entrypoint_language != (uint32_t)SXML_PROGRAM_LANGUAGE_NONE) {
        return (sxml_program_language)bundle_info->entrypoint_language;
    }
    switch ((sxml_bundle_entry_kind)entry_info->kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_PROGRAM_LANGUAGE_XPATH;
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_PROGRAM_LANGUAGE_XSLT;
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    case SXML_BUNDLE_ENTRY_KIND_NONE:
    case SXML_BUNDLE_ENTRY_KIND_XML:
    case SXML_BUNDLE_ENTRY_KIND_JSON:
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
    case SXML_BUNDLE_ENTRY_KIND_IXML:
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
    default:
        return SXML_PROGRAM_LANGUAGE_NONE;
    }
}

typedef struct sxml_host_bundle_resolved_entry {
    sxml_host_bundle_entry_info info;
    sxml_byte_view payload;
    sxml_program_language language;
} sxml_host_bundle_resolved_entry;

static sxml_host_value *sxml_host_bundle_run_xpath(
    sxml_host_processor *processor, const sxml_host_bundle_resolved_entry *entry,
    const sxml_host_bundle_run_request *request) {
    sxml_host_expression *expression = NULL;
    void *values_memory = NULL;
    const sxml_host_value **variable_values = NULL;
    size_t variable_count = 0U;

    if (entry->info.encoding == (uint32_t)SXML_BUNDLE_ENTRY_ENCODING_SXMLC) {
        expression = sxml_host_expression_load(processor, &entry->payload);
        if (expression == NULL) {
            return NULL;
        }
        sxml_host_expression_description description = {0};
        sxml_host_expression_describe(expression, &description);
        variable_count = description.variable_count;
        const sxml_status alloc_status = sxml_host_allocate_array(
            processor->allocator,
            (sxml_host_array_request){
                .element = {.byte_count = sizeof(const sxml_host_value *),
                            .alignment = alignof(const sxml_host_value *)},
                .element_count = variable_count},
            &values_memory);
        if (alloc_status != SXML_STATUS_OK) {
            sxml_host_expression_destroy(expression);
            sxml_host_fail(processor, alloc_status);
            return NULL;
        }
        variable_values = values_memory;
        for (size_t declared_index = 0; declared_index < variable_count; declared_index += 1U) {
            const sxml_host_value *matched = NULL;
            const sxml_host_variable target_variable = description.variables[declared_index];
            for (size_t binding_index = 0; binding_index < request->variables.binding_count;
                 binding_index += 1U) {
                if (sxml_host_binding_matches_variable(
                        request->variables.bindings[binding_index].name, target_variable)) {
                    matched = request->variables.bindings[binding_index].value;
                    break;
                }
            }
            variable_values[declared_index] = matched;
        }
    } else {
        variable_count = request->variables.binding_count;
        void *variables_memory = NULL;
        sxml_status alloc_status = sxml_host_allocate_array(
            processor->allocator,
            (sxml_host_array_request){.element = {.byte_count = sizeof(sxml_host_variable),
                                                  .alignment = alignof(sxml_host_variable)},
                                      .element_count = variable_count},
            &variables_memory);
        if (alloc_status == SXML_STATUS_OK) {
            alloc_status = sxml_host_allocate_array(
                processor->allocator,
                (sxml_host_array_request){
                    .element = {.byte_count = sizeof(const sxml_host_value *),
                                .alignment = alignof(const sxml_host_value *)},
                    .element_count = variable_count},
                &values_memory);
        }
        if (alloc_status != SXML_STATUS_OK) {
            sxml_allocator_release(processor->allocator, variables_memory);
            sxml_allocator_release(processor->allocator, values_memory);
            sxml_host_fail(processor, alloc_status);
            return NULL;
        }
        sxml_host_variable *variables = variables_memory;
        variable_values = values_memory;
        for (size_t binding_index = 0; binding_index < variable_count; binding_index += 1U) {
            variables[binding_index] = (sxml_host_variable){
                .namespace_uri = request->variables.bindings[binding_index].name.namespace_uri,
                .local_name = request->variables.bindings[binding_index].name.local_name};
            variable_values[binding_index] = request->variables.bindings[binding_index].value;
        }
        const sxml_host_compile_request compile_request = {
            .expression_text = entry->payload,
            .static_base_uri = entry->info.uri,
            .namespaces = NULL,
            .namespace_count = 0U,
            .variables = variables,
            .variable_count = variable_count,
        };
        expression = sxml_host_compile(processor, &compile_request);
        sxml_allocator_release(processor->allocator, variables_memory);
        if (expression == NULL) {
            sxml_allocator_release(processor->allocator, values_memory);
            return NULL;
        }
    }

    const sxml_host_evaluate_request evaluate_request = {
        .context_value = request->context_value,
        .variable_values = variable_values,
        .variable_value_count = variable_count,
    };
    sxml_host_value *result = sxml_host_evaluate(expression, &evaluate_request);
    sxml_allocator_release(processor->allocator, values_memory);
    sxml_host_expression_destroy(expression);
    return result;
}

static sxml_host_value *sxml_host_bundle_run_xquery(
    sxml_host_processor *processor, const sxml_host_bundle_resolved_entry *entry,
    const sxml_host_bundle_run_request *request) {
    sxml_host_query *query = NULL;
    if (entry->info.encoding == (uint32_t)SXML_BUNDLE_ENTRY_ENCODING_SXMLC) {
        query = sxml_host_query_load(processor, &entry->payload);
    } else {
        const sxml_host_query_compile_request compile_request = {
            .query_text = entry->payload,
            .static_base_uri = entry->info.uri,
            .namespaces = NULL,
            .namespace_count = 0U,
        };
        query = sxml_host_query_compile(processor, &compile_request);
    }
    if (query == NULL) {
        return NULL;
    }
    sxml_host_query_evaluate_request evaluate_request = {
        .context_value = request->context_value,
        .variables = request->variables,
        .accepts_put_documents = 0U,
        .side_results = {.side_results = NULL, .side_result_count = 0U},
    };
    sxml_host_value *result = sxml_host_query_evaluate(query, &evaluate_request);
    sxml_host_bundle_release_side_results(evaluate_request.side_results);
    sxml_host_query_destroy(query);
    return result;
}

static sxml_host_value *sxml_host_bundle_run_xslt(
    sxml_host_processor *processor, const sxml_host_bundle_resolved_entry *entry,
    const sxml_host_bundle_run_request *request) {
    sxml_host_stylesheet *stylesheet = NULL;
    if (entry->info.encoding == (uint32_t)SXML_BUNDLE_ENTRY_ENCODING_SXMLC) {
        stylesheet = sxml_host_stylesheet_load(processor, &entry->payload);
    } else {
        const sxml_host_stylesheet_compile_request compile_request = {
            .stylesheet_text = entry->payload,
            .static_base_uri = entry->info.uri,
            .static_parameters = {.bindings = NULL, .binding_count = 0U},
        };
        stylesheet = sxml_host_stylesheet_compile(processor, &compile_request);
    }
    if (stylesheet == NULL) {
        return NULL;
    }
    sxml_host_transform_request transform_request = {
        .global_context_item = request->context_value,
        .initial_match_selection = request->context_value,
        .stylesheet_parameters = request->variables,
        .invocation_kind = (uint32_t)SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES,
        .result_delivery = (uint32_t)SXML_XSLT_RESULT_DELIVERY_RAW,
        .result_document_delivery = (uint32_t)SXML_XSLT_RESULT_DELIVERY_RAW,
    };
    sxml_host_value *result = sxml_host_stylesheet_transform(stylesheet, &transform_request);
    sxml_host_bundle_release_side_results(transform_request.side_results);
    sxml_host_stylesheet_destroy(stylesheet);
    return result;
}

sxml_host_value *sxml_host_processor_run_bundle(sxml_host_processor *processor,
                                                const sxml_host_bundle_run_request *request) {
    if (processor == NULL) {
        return NULL;
    }
    sxml_host_begin(processor);
    if (request == NULL || request->bundle == NULL ||
        (request->variables.bindings == NULL && request->variables.binding_count > 0U)) {
        sxml_host_bundle_fail_with_message(
            processor, SXML_STATUS_INVALID_ARGUMENT,
            SXML_BYTE_VIEW_FROM_LITERAL("bundle run request requires an opened bundle"));
        return NULL;
    }

    sxml_host_bundle_info bundle_info = {0};
    uint32_t status = sxml_host_bundle_get_info(request->bundle, &bundle_info);
    if (status != (uint32_t)SXML_STATUS_OK) {
        sxml_host_fail(processor, (sxml_status)status);
        return NULL;
    }

    const bool uses_default_entrypoint = request->entry_uri.byte_count == 0U;
    const sxml_byte_view target_uri =
        uses_default_entrypoint ? bundle_info.entrypoint_uri : request->entry_uri;
    if (target_uri.byte_count == 0U) {
        sxml_host_bundle_fail_with_message(
            processor, SXML_STATUS_INVALID_ARGUMENT,
            SXML_BYTE_VIEW_FROM_LITERAL("bundle has no entrypoint URI; pass entry_uri"));
        return NULL;
    }

    uint32_t entry_index = 0U;
    status = sxml_host_bundle_find_uri(request->bundle, &target_uri, &entry_index);
    if (status != (uint32_t)SXML_STATUS_OK) {
        sxml_host_bundle_fail_with_message(
            processor, (sxml_status)status,
            SXML_BYTE_VIEW_FROM_LITERAL("bundle entry URI not found"));
        return NULL;
    }

    sxml_host_bundle_resolved_entry resolved = {0};
    status = sxml_host_bundle_get_entry(request->bundle, entry_index, &resolved.info);
    if (status != (uint32_t)SXML_STATUS_OK) {
        sxml_host_fail(processor, (sxml_status)status);
        return NULL;
    }
    status = sxml_host_bundle_read_entry(request->bundle, entry_index, &resolved.payload);
    if (status != (uint32_t)SXML_STATUS_OK) {
        sxml_host_bundle_fail_with_message(
            processor, (sxml_status)status,
            SXML_BYTE_VIEW_FROM_LITERAL("bundle entry payload is not loaded"));
        return NULL;
    }

    resolved.language =
        sxml_host_bundle_language_for_entry(&bundle_info, &resolved.info, uses_default_entrypoint);
    if (resolved.language == SXML_PROGRAM_LANGUAGE_SCHEMATRON) {
        sxml_host_bundle_fail_with_message(
            processor, SXML_STATUS_INVALID_ARGUMENT,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "Schematron bundle entries return a validation report; use mountBundle and loadSchematron"));
        return NULL;
    }
    if (resolved.language == SXML_PROGRAM_LANGUAGE_NONE) {
        sxml_host_bundle_fail_with_message(
            processor, SXML_STATUS_INVALID_ARGUMENT,
            SXML_BYTE_VIEW_FROM_LITERAL(
                "bundle entry is not a runnable XPath, XQuery, or XSLT program"));
        return NULL;
    }

    /* Save any previously mounted bundle resolver and restore it on exit. */
    sxml_bundle_resolver *previous_resolver = processor->bundle_resolver;
    sxml_bundle_resolver *temporary_resolver = NULL;
    const sxml_status resolver_status = sxml_bundle_resolver_create(
        &(sxml_bundle_resolver_configuration){.allocator = processor->allocator,
                                              .bundle = request->bundle->bundle},
        &temporary_resolver);
    if (resolver_status != SXML_STATUS_OK) {
        sxml_host_fail(processor, resolver_status);
        return NULL;
    }
    processor->bundle_resolver = temporary_resolver;

    sxml_host_value *result = NULL;
    switch (resolved.language) {
    case SXML_PROGRAM_LANGUAGE_XPATH:
        result = sxml_host_bundle_run_xpath(processor, &resolved, request);
        break;
    case SXML_PROGRAM_LANGUAGE_XQUERY:
        result = sxml_host_bundle_run_xquery(processor, &resolved, request);
        break;
    case SXML_PROGRAM_LANGUAGE_XSLT:
        result = sxml_host_bundle_run_xslt(processor, &resolved, request);
        break;
    case SXML_PROGRAM_LANGUAGE_NONE:
    case SXML_PROGRAM_LANGUAGE_SCHEMATRON:
    default:
        break;
    }

    processor->bundle_resolver = previous_resolver;
    sxml_bundle_resolver_destroy(temporary_resolver);
    return result;
}

uint32_t sxml_host_bundle_write(sxml_host_processor *processor,
                                const sxml_host_bundle_write_request *request) {
    if (processor == NULL || request == NULL ||
        (request->entries == NULL && request->entry_count > 0U)) {
        return (uint32_t)SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_host_begin(processor);
    sxml_output_stream output_stream;
    sxml_status status = sxml_host_output_begin(processor, &output_stream);
    if (status != SXML_STATUS_OK) {
        sxml_host_fail(processor, status);
        return (uint32_t)status;
    }

    sxml_bundle_write_entry *entries = NULL;
    if (request->entry_count > 0U) {
        void *entries_memory = NULL;
        const sxml_status alloc_status = sxml_allocator_allocate(
            processor->allocator,
            (sxml_allocation_request){
                .byte_count = request->entry_count * sizeof(sxml_bundle_write_entry),
                .alignment = alignof(sxml_bundle_write_entry)},
            &entries_memory);
        if (alloc_status != SXML_STATUS_OK) {
            status = sxml_host_output_end(processor, alloc_status);
            sxml_host_fail(processor, status);
            return (uint32_t)status;
        }
        entries = entries_memory;
        for (size_t index = 0; index < request->entry_count; index += 1U) {
            const sxml_host_bundle_write_entry *source = &request->entries[index];
            entries[index] = (sxml_bundle_write_entry){
                .path = source->path,
                .uri = source->uri,
                .media_type = source->media_type,
                .phase = source->phase,
                .kind = (sxml_bundle_entry_kind)source->kind,
                .encoding = (sxml_bundle_entry_encoding)source->encoding,
                .content = source->content,
            };
        }
    }

    status = sxml_bundle_write(&(sxml_bundle_write_request){
        .allocator = processor->allocator,
        .output_stream = output_stream,
        .compression = (sxml_bundle_compression)request->compression,
        .name = request->name,
        .base_uri = request->base_uri,
        .entrypoint_uri = request->entrypoint_uri,
        .entrypoint_language = (sxml_program_language)request->entrypoint_language,
        .entries = entries,
        .entry_count = request->entry_count});
    sxml_allocator_release(processor->allocator, entries);
    status = sxml_host_output_end(processor, status);
    if (status != SXML_STATUS_OK) {
        sxml_host_fail(processor, status);
    }
    return (uint32_t)status;
}
