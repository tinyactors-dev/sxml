#include "htwo.h"
#include "h2.h"
#include "memory.h"

typedef exports_examples_wire_api_parser_t parser;
typedef exports_examples_wire_api_frame_t frame;
struct exports_examples_wire_api_parser_t {
    struct h2_reader reader;
    uint64_t total, start;
    size_t allocated;
    frame *frames;
    size_t used, capacity;
};
static exports_examples_wire_api_status_t public_status(enum h2_status s) {
    switch (s) {
    case H2_OK: return EXPORTS_EXAMPLES_WIRE_API_STATUS_OK;
    case H2_PROTOCOL_ERROR: return EXPORTS_EXAMPLES_WIRE_API_STATUS_PROTOCOL_ERROR;
    case H2_FRAME_SIZE_ERROR: return EXPORTS_EXAMPLES_WIRE_API_STATUS_FRAME_SIZE_ERROR;
    case H2_TRUNCATED: return EXPORTS_EXAMPLES_WIRE_API_STATUS_TRUNCATED;
    case H2_STREAM_FRAME_SIZE_ERROR: return EXPORTS_EXAMPLES_WIRE_API_STATUS_STREAM_FRAME_SIZE_ERROR;
    default: return EXPORTS_EXAMPLES_WIRE_API_STATUS_BAD_CALL;
    }
}
void h2_on_frame(void *host, const struct h2_frame *f, const uint8_t *payload, enum h2_status s) {
    parser *p = host;
    if (p->used == p->capacity) {
        if (p->capacity > SIZE_MAX / 2) __builtin_trap();
        size_t cap = p->capacity ? 2 * p->capacity : 4;
        frame *next = bc_array(cap, sizeof(*next));
        bc_copy(next, p->frames, p->used * sizeof(*next));
        boundary_free(p->frames);
        p->frames = next;
        p->capacity = cap;
    }
    uint8_t *data = bc_array(f->length, 1);
    bc_copy(data, payload, f->length);
    p->frames[p->used++] = (frame){p->start, f->type, f->flags, f->stream, {data, f->length}, public_status(s)};
}
exports_examples_wire_api_own_parser_t exports_examples_wire_api_constructor_parser(exports_examples_wire_api_peer_t peer) {
    parser *p = bc_array(1, sizeof(*p));
    p->allocated = 16384;
    p->total = p->start = 0;
    h2_init(&p->reader, peer == EXPORTS_EXAMPLES_WIRE_API_PEER_CLIENT ? H2_CLIENT : H2_SERVER,
            p, bc_array(p->allocated, 1), p->allocated);
    p->frames = NULL;
    p->used = p->capacity = 0;
    return exports_examples_wire_api_parser_new(p);
}
void exports_examples_wire_api_method_parser_feed(parser *p, htwo_list_u8_t *chunk, exports_examples_wire_api_batch_t *result) {
    struct h2_reader *r = &p->reader;
    enum h2_status s = h2_feed(r, NULL, 0);
    size_t pos = 0;
    while (s == H2_OK && pos < chunk->len) {
        size_t n;
        if (r->preface < 24) { p->start = p->total; n = 1; }
        else if (!r->in_payload) {
            if (!r->have) p->start = p->total;
            n = sizeof(r->header) - r->have;
        } else n = r->frame.length - r->have;
        if (n > chunk->len - pos) n = chunk->len - pos;
        s = h2_feed(r, chunk->ptr + pos, n);
        pos += n;
        p->total += n;
    }
    *result = (exports_examples_wire_api_batch_t){{p->frames, p->used}, public_status(s),
                                                  s == H2_OK ? p->total : p->start};
    p->frames = NULL;
    p->used = p->capacity = 0;
    RELEASE_INPUT(htwo_list_u8_free, chunk);
}
exports_examples_wire_api_status_t exports_examples_wire_api_method_parser_finish(parser *p) {
    return public_status(h2_finish(&p->reader));
}
exports_examples_wire_api_status_t exports_examples_wire_api_method_parser_set_frame_limit(parser *p, uint32_t limit) {
    if (p->reader.closed || limit < 16384 || limit > 0xffffff) return EXPORTS_EXAMPLES_WIRE_API_STATUS_BAD_CALL;
    if (limit > p->allocated) {
        uint8_t *workspace = bc_array(limit, 1);
        if (p->reader.in_payload) bc_copy(workspace, p->reader.payload, p->reader.have);
        boundary_free(p->reader.payload);
        p->reader.payload = workspace;
        p->allocated = limit;
    }
    p->reader.max_frame = limit;
    return EXPORTS_EXAMPLES_WIRE_API_STATUS_OK;
}
void exports_examples_wire_api_parser_destructor(parser *p) {
    boundary_free(p->reader.payload);
    boundary_free(p);
}
