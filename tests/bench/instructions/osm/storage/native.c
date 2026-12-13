/* POSIX fixes the name of its feature-test macro. */
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming) */
#include "native.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

struct mapped_allocation {
    void *bytes;
    size_t byte_count;
    mapped_allocation *next;
};

static sxml_status allocate(void *state, sxml_allocation_request request, void **memory) {
    native_document_store *store = state;
    if (request.byte_count < 1048576 || request.alignment > store->page_size) {
        return sxml_allocator_allocate(sxml_default_allocator(), request, memory);
    }
    if (request.byte_count > store->maximum_bytes - store->byte_count ||
        request.byte_count > INT64_MAX) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    char path[4096];
    const int size = snprintf(path, sizeof(path), "%s/sxml-arena-XXXXXX", store->directory);
    if (size < 0 || (size_t)size >= sizeof path) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    void *entry_memory = NULL;
    if (sxml_allocator_allocate(sxml_default_allocator(),
                                (sxml_allocation_request){.byte_count = sizeof(mapped_allocation),
                                                          .alignment = _Alignof(mapped_allocation)},
                                &entry_memory) != SXML_STATUS_OK) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    mapped_allocation *entry = entry_memory;
    const int descriptor = mkstemp(path);
    if (descriptor < 0) {
        sxml_allocator_release(sxml_default_allocator(), entry);
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    void *mapping = MAP_FAILED;
    if (unlink(path) == 0 && posix_fallocate(descriptor, 0, (off_t)request.byte_count) == 0) {
        mapping = mmap(NULL, request.byte_count, PROT_READ | PROT_WRITE, MAP_SHARED, descriptor, 0);
    }
    (void)close(descriptor);
    if (mapping == MAP_FAILED) {
        sxml_allocator_release(sxml_default_allocator(), entry);
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    *entry = (mapped_allocation){.bytes = mapping, .byte_count = request.byte_count,
        .next = store->allocations};
    store->allocations = entry;
    store->byte_count += request.byte_count;
    if (store->peak_byte_count < store->byte_count) {
        store->peak_byte_count = store->byte_count;
    }
    *memory = mapping;
    return SXML_STATUS_OK;
}

static void release(void *state, void *memory) {
    native_document_store *store = state;
    mapped_allocation **link = &store->allocations;
    while (*link != NULL && (*link)->bytes != memory) {
        link = &(*link)->next;
    }
    if (*link == NULL) {
        sxml_allocator_release(sxml_default_allocator(), memory);
        return;
    }
    mapped_allocation *entry = *link;
    *link = entry->next;
    (void)munmap(entry->bytes, entry->byte_count);
    store->byte_count -= entry->byte_count;
    sxml_allocator_release(sxml_default_allocator(), entry);
}

sxml_allocator native_document_allocator(native_document_store *store) {
    static const sxml_allocator_operations operations = {.allocate = allocate, .release = release};
    const long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) {
        return (sxml_allocator){0};
    }
    store->page_size = (size_t)page_size;
    return (sxml_allocator){.state = store, .operations = &operations};
}
