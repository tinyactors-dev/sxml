#include "argv.h"
#include "memory.h"

static inline bc_span at(const argv_list_string_t *words, uint64_t index) {
    argv_string_t s = words->ptr[index - 1];
    return (bc_span){s.ptr, s.len};
}
static inline bool starts(bc_span word, bc_span prefix) {
    if (prefix.len > word.len) return false;
    for (size_t j = 0; j < prefix.len; ++j)
        if (word.ptr[j] != prefix.ptr[j]) return false;
    return true;
}
static inline bool equal(bc_span a, bc_span b) {
    return a.len == b.len && starts(a, b);
}
static inline bc_span after(bc_span s, bc_span prefix) {
    while (s.len >= prefix.len) {
        if (starts(s, prefix)) return (bc_span){s.ptr + prefix.len, s.len - prefix.len};
        ++s.ptr;
        --s.len;
    }
    return (bc_span){NULL, 0};
}
static inline bool decimal(bc_span s, unsigned width, unsigned *out) {
    if (!s.len || s.len > width) return false;
    unsigned n = 0;
    for (size_t j = 0; j < s.len; ++j) {
        if (s.ptr[j] < '0' || s.ptr[j] > '9') return false;
        n = n * 10 + (s.ptr[j] - '0');
    }
    *out = n;
    return true;
}
