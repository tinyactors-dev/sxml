#ifndef SXML_STORAGE_BENCH_NATIVE_H
#define SXML_STORAGE_BENCH_NATIVE_H

#include "sxml/memory.h"

typedef struct mapped_allocation mapped_allocation;

typedef struct native_document_store {
    const char *directory;
    size_t page_size;
    size_t byte_count;
    size_t peak_byte_count;
    size_t maximum_bytes;
    mapped_allocation *allocations;
} native_document_store;

/* A temporary, file-backed allocator for address-stable document storage.
   The mapped bytes are private to the document and have no portable format. */
sxml_allocator native_document_allocator(native_document_store *store);

#endif
