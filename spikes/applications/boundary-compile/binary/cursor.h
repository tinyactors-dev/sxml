#ifndef BC_CURSOR_H
#define BC_CURSOR_H
#include "memory.h"
#include <stdbool.h>

/* The binding supplies section sizes and an exact-read callback. Each cursor
   caches one page. Reads are always checked against its logical limit. */
typedef struct {
    uint64_t size, pos, limit, page;
    size_t cached;
    unsigned char bytes[512];
} cursor;
typedef struct { uint64_t v[4]; } cursor_row;
typedef struct { uint64_t scope, key, value; } cursor_bucket;
typedef struct {
    cursor_row *rows;
    size_t used, capacity;
    cursor_bucket *index;
    size_t indexed, buckets;
} cursor_store;
typedef struct {
    uint32_t object;
    bool big, failed;
    uint8_t part, reason;
    uint64_t offset;
    cursor_store store;
} cursor_core;

static bool cursor_host(uint32_t object, uint8_t part, uint64_t offset, uint32_t size, uint8_t *out);

static inline void cursor_fail(cursor_core *c, uint8_t part, uint64_t at, uint8_t why) {
    if (!c->failed) {
        c->failed = true;
        c->part = part;
        c->offset = at;
        c->reason = why;
    }
}
static inline uint8_t cursor_byte(cursor_core *c, cursor *s, uint8_t part) {
    if (s->pos >= s->limit) {
        cursor_fail(c, part, s->pos, WHY_TRUNCATED);
        return 0;
    }
    if (!s->cached || s->pos < s->page || s->pos - s->page >= s->cached) {
        s->page = s->pos - s->pos % sizeof(s->bytes);
        uint64_t left = s->size - s->page;
        s->cached = left < sizeof(s->bytes) ? (size_t)left : sizeof(s->bytes);
        if (!cursor_host(c->object, part, s->page, (uint32_t)s->cached, s->bytes)) {
            cursor_fail(c, part, s->pos, WHY_HOST_READ);
            return 0;
        }
    }
    return s->bytes[s->pos++ - s->page];
}
static inline uint64_t cursor_number(cursor_core *c, cursor *s, uint8_t p, uint64_t width) {
    if (width > 8 || !width) { cursor_fail(c,p,s->pos,WHY_OVERFLOW); return 0; }
    uint64_t value = 0;
    for (unsigned i = 0; i < width && !c->failed; i++) {
        unsigned shift = 8 * (c->big ? (unsigned)width - i - 1 : i);
        value |= (uint64_t)cursor_byte(c,s,p) << shift;
    }
    return value;
}
static inline uint64_t cursor_leb(cursor_core *c, cursor *s, uint8_t p, bool sign) {
    uint64_t start = s->pos, value = 0;
    for (unsigned i = 0; i < 10; i++) {
        unsigned byte = cursor_byte(c,s,p), payload = byte & 127;
        if (c->failed) return 0;
        if (i == 9 && (sign ? (payload != 0 && payload != 127) : payload > 1)) break;
        value |= (uint64_t)payload << (i * 7);
        if (!(byte & 128)) {
            if (sign && (byte & 64) && i < 9) value |= UINT64_MAX << (7 * (i+1));
            return value;
        }
    }
    cursor_fail(c,p,start,WHY_OVERFLOW);
    return 0;
}
static inline uint64_t cursor_string(cursor_core *c, cursor *s, uint8_t p) {
    uint64_t start = s->pos;
    while (s->pos < s->limit && !c->failed) {
        if (cursor_byte(c,s,p) == 0 && !c->failed) return s->pos - start - 1;
    }
    cursor_fail(c,p,start,WHY_UNTERMINATED);
    return 0;
}
static inline void cursor_append(cursor_store *s, cursor_row row) {
    if (s->used == s->capacity) {
        if (s->capacity > SIZE_MAX / 2) __builtin_trap();
        s->capacity = s->capacity ? 2 * s->capacity : 16;
        cursor_row *next = bc_array(s->capacity,sizeof(*next));
        bc_copy(next,s->rows,s->used * sizeof(*next));
        boundary_free(s->rows);
        s->rows = next;
    }
    s->rows[s->used++] = row;
}
static inline size_t cursor_slot(cursor_store *s, uint64_t scope, uint64_t key) {
    uint64_t hash = key ^ (scope * UINT64_C(0x9e3779b97f4a7c15));
    hash = (hash ^ (hash >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    size_t i = (size_t)(hash ^ (hash >> 31)) & (s->buckets-1);
    while (s->index[i].value && (s->index[i].scope != scope || s->index[i].key != key))
        i = (i+1) & (s->buckets-1);
    return i;
}
static inline void cursor_index(cursor_store *s, uint64_t scope, uint64_t key, uint64_t value) {
    if (s->indexed >= s->buckets/2) {
        size_t old_count = s->buckets;
        cursor_bucket *old = s->index;
        if (old_count > SIZE_MAX/2) __builtin_trap();
        s->buckets = old_count ? old_count*2 : 32;
        s->index = bc_array(s->buckets,sizeof(*old));
        for (size_t i=0; i<s->buckets; i++) s->index[i].value = 0;
        for (size_t i=0; i<old_count; i++)
            if (old[i].value) s->index[cursor_slot(s,old[i].scope,old[i].key)] = old[i];
        boundary_free(old);
    }
    size_t i = cursor_slot(s,scope,key);
    if (!s->index[i].value) s->indexed++;
    s->index[i] = (cursor_bucket){scope,key,value};
}
static inline uint64_t cursor_lookup(cursor_store *s, uint64_t scope, uint64_t key) {
    return s->buckets ? s->index[cursor_slot(s,scope,key)].value : 0;
}
static inline uint64_t cursor_cell(cursor_store *s, uint64_t row, uint64_t field) {
    if (row >= s->used || field >= 4) __builtin_trap();
    return s->rows[row].v[field];
}
#endif
