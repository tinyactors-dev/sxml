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
