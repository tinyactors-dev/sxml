#ifndef BOUNDARY_MEMORY_H
#define BOUNDARY_MEMORY_H
#include <stdint.h>
#include <stddef.h>
typedef struct { const uint8_t *ptr; size_t len; } bc_span;
#ifdef __wasm__
#include <stdlib.h>
#define boundary_alloc malloc
#define boundary_free free
#define RELEASE_INPUT(fn, arg) fn(arg)
#else
/* Supplied by the native embedder. Allocate with alignment suitable for any C type.
   Free accepts NULL. Native call arguments are borrowed for the call. */
void *boundary_alloc(size_t size);
void boundary_free(void *ptr);
#define RELEASE_INPUT(fn, arg) ((void)0)
#endif
static inline void *bc_array(size_t count, size_t width) {
    if (!count) return NULL;
    if (count > SIZE_MAX / width) __builtin_trap();
    void *p = boundary_alloc(count * width);
    if (!p) __builtin_trap();
    return p;
}
static inline void *bc_copy(void *dest, const void *src, size_t n) {
    unsigned char *d = dest;
    const unsigned char *s = src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
    return dest;
}
static inline size_t bc_strlen(const char *s) {
    size_t i = 0;
    while (s[i]) ++i;
    return i;
}
#endif
