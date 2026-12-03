#ifndef BC_COLLECTIONS_H
#define BC_COLLECTIONS_H
#include "memory.h"
#include <stdbool.h>

typedef struct {
    uint32_t hash;  /* zero denotes a free slot, including when a stored key is empty */
    size_t len;
    uint8_t *key;
} bc_bucket;
typedef struct { bc_bucket *slots; size_t cap, used; } bc_set;

static inline uint8_t *bc_bytes(const uint8_t *ptr, size_t len) {
    return bc_copy(bc_array(len, 1), ptr, len);
}
static inline uint32_t bc_hash(const uint8_t *s, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) h = (h ^ s[i]) * 16777619u;
    return h ? h : 1;
}
static inline size_t bc_slot(const bc_set *set, const uint8_t *s, size_t len, uint32_t h) {
    size_t i = h & (set->cap - 1);
    while (set->slots[i].hash) {
        const bc_bucket *b = &set->slots[i];
        if (b->hash == h && b->len == len) {
            size_t j = 0;
            while (j < len && b->key[j] == s[j]) ++j;
            if (j == len) break;
        }
        i = (i + 1) & (set->cap - 1);
    }
    return i;
}
static inline bool bc_contains(const bc_set *set, const uint8_t *p, size_t len) {
    return set->cap && set->slots[bc_slot(set, p, len, bc_hash(p,len))].hash;
}
static inline size_t bc_capacity(size_t cap) {
    if (cap > SIZE_MAX / 2) __builtin_trap();
    return cap ? cap * 2 : 8;
}
static inline void bc_insert(bc_set *set, const uint8_t *p, size_t len) {
    uint32_t h = bc_hash(p,len);
    size_t i = set->cap ? bc_slot(set,p,len,h) : 0;
    if (set->cap && set->slots[i].hash) return;
    if (set->used == set->cap/2) {
        size_t old_cap = set->cap;
        bc_bucket *old = set->slots;
        set->cap = bc_capacity(old_cap);
        set->slots = bc_array(set->cap,sizeof(*old));
        for (size_t j = 0; j < set->cap; ++j) set->slots[j].hash = 0;
        for (size_t j = 0; j < old_cap; ++j) {
            bc_bucket b = old[j];
            if (b.hash) set->slots[bc_slot(set,b.key,b.len,b.hash)] = b;
        }
        boundary_free(old);
        i = bc_slot(set,p,len,h);
    }
    set->slots[i] = (bc_bucket){h,len,bc_bytes(p,len)};
    ++set->used;
}
static inline void bc_drop_set(bc_set *set) {
    for (size_t i = 0; i < set->cap; ++i)
        if (set->slots[i].hash) boundary_free(set->slots[i].key);
    boundary_free(set->slots);
}
static inline void *bc_grow(void *ptr, size_t *capacity, size_t width) {
    size_t next = bc_capacity(*capacity);
    void *result = bc_array(next,width);
    bc_copy(result,ptr,*capacity * width);
    boundary_free(ptr);
    *capacity = next;
    return result;
}
#endif
