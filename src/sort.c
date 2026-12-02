/*
 * Sorting an array in place (src/sort_internal.h; packet 3.15, D161): the
 * heapsort that the XQuery prolog, the attributes of a direct element
 * constructor, the order of global initializers and XSLT's character maps
 * had each written for their own element type.
 *
 * Golden file: src/hash.c (a small internal module of plain functions).
 */
#include "sort_internal.h"

#include <stdint.h>
#include <string.h>

/* Bytes swapped at a time. */
#define SXML_SORT_SWAP_CHUNK_BYTE_COUNT ((size_t)64)

/* The element at position. */
static uint8_t *element_at(const sxml_sort_request *request, size_t position) {
    return (uint8_t *)request->elements + (position * request->element_size);
}

static bool element_is_before(const sxml_sort_request *request, size_t first,
                              size_t second) {
    return request->is_before(request->state,
                              (sxml_sort_pair){.first = element_at(request, first),
                                               .second = element_at(request, second)});
}

static void swap_elements(const sxml_sort_request *request, size_t first, size_t second) {
    uint8_t *first_bytes = element_at(request, first);
    uint8_t *second_bytes = element_at(request, second);
    uint8_t chunk[SXML_SORT_SWAP_CHUNK_BYTE_COUNT];
    size_t offset = 0;
    while (offset < request->element_size) {
        size_t chunk_byte_count = request->element_size - offset;
        if (chunk_byte_count > sizeof(chunk)) {
            chunk_byte_count = sizeof(chunk);
        }
        memcpy(chunk, first_bytes + offset, chunk_byte_count);
        memcpy(first_bytes + offset, second_bytes + offset, chunk_byte_count);
        memcpy(second_bytes + offset, chunk, chunk_byte_count);
        offset += chunk_byte_count;
    }
}

/* The bounds of a heap: its root and how many elements it has. */
typedef struct heap_bounds {
    size_t root;
    size_t element_count;
} heap_bounds;

/* Moves the element at heap.root down the heap of the first
   heap.element_count elements. */
static void sift_down(const sxml_sort_request *request, heap_bounds heap) {
    size_t parent = heap.root;
    for (;;) {
        size_t largest = parent;
        const size_t left = (2 * parent) + 1;
        const size_t right = left + 1;
        if (left < heap.element_count && element_is_before(request, largest, left)) {
            largest = left;
        }
        if (right < heap.element_count && element_is_before(request, largest, right)) {
            largest = right;
        }
        if (largest == parent) {
            return;
        }
        swap_elements(request, parent, largest);
        parent = largest;
    }
}

void sxml_sort_in_place(const sxml_sort_request *request) {
    const size_t count = request->element_count;
    if (count < 2 || request->element_size == 0) {
        return;
    }
    for (size_t heap_root = count / 2; heap_root > 0; heap_root -= 1) {
        sift_down(request, (heap_bounds){.root = heap_root - 1, .element_count = count});
    }
    for (size_t heap_end = count; heap_end > 1; heap_end -= 1) {
        swap_elements(request, 0, heap_end - 1);
        sift_down(request, (heap_bounds){.root = 0, .element_count = heap_end - 1});
    }
}

static inline uint64_t radix_value(const void *source, size_t index, const int64_t *keys) {
    return (uint64_t)(keys == NULL ? ((const int64_t *)source)[index]
                                   : keys[((const size_t *)source)[index]]);
}

static inline void radix_sort(void *values, void *scratch, size_t count, const int64_t *keys,
                              int64_t minimum, int64_t maximum, bool descending) {
    const uint64_t invert = descending ? UINT64_MAX : 0;
    const uint64_t base = (uint64_t)(descending ? maximum : minimum) ^ invert;
    uint64_t width = (uint64_t)maximum - (uint64_t)minimum;
    void *source = values;
    void *destination = scratch;
    for (unsigned shift = 0; width != 0; width >>= 8, shift += 8) {
        size_t positions[256] = {0};
        for (size_t i = 0; i < count; ++i) {
            const uint64_t key = (radix_value(source, i, keys) ^ invert) - base;
            positions[(key >> shift) & UINT64_C(255)] += 1;
        }
        size_t start = 0;
        for (size_t i = 0; i < 256; ++i) {
            const size_t length = positions[i];
            positions[i] = start;
            start += length;
        }
        for (size_t i = 0; i < count; ++i) {
            const uint64_t key = (radix_value(source, i, keys) ^ invert) - base;
            const size_t position = positions[(key >> shift) & UINT64_C(255)]++;
            if (keys == NULL) {
                ((int64_t *)destination)[position] = ((const int64_t *)source)[i];
            } else {
                ((size_t *)destination)[position] = ((const size_t *)source)[i];
            }
        }
        void *previous = source;
        source = destination;
        destination = previous;
    }
    if (source != values) {
        const size_t entry_size = keys == NULL ? sizeof(int64_t) : sizeof(size_t);
        memcpy(values, source, count * entry_size);
    }
}

void sxml_sort_integer_radix(int64_t *values, int64_t *scratch, size_t count,
                             int64_t minimum, int64_t maximum) {
    radix_sort(values, scratch, count, NULL, minimum, maximum, false);
}

void sxml_sort_integer_indices(size_t *indices, size_t *scratch, size_t count,
                               const int64_t *keys, int64_t minimum, int64_t maximum,
                               bool descending) {
    radix_sort(indices, scratch, count, keys, minimum, maximum, descending);
}
