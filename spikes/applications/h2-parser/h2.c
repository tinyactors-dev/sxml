#include "h2.h"

static const uint8_t magic[] = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
size_t h2_reader_size(void) { return sizeof(struct h2_reader); }
enum h2_status h2_init(struct h2_reader *r, enum h2_peer peer, void *host,
                       uint8_t *workspace, uint32_t receive_max) {
    if (!r || !workspace || receive_max < 16384 || receive_max > 0xffffff ||
        (peer != H2_CLIENT && peer != H2_SERVER)) return H2_BAD_CALL;
    r->payload = workspace;
    r->host = host;
    r->max_frame = receive_max;
    r->have = r->pending = r->in_payload = r->busy = r->closed = 0;
    r->first = 1;
    r->preface = peer == H2_CLIENT ? 0 : sizeof(magic) - 1;
    return H2_OK;
}

enum h2_status h2_feed(struct h2_reader *r, const uint8_t *b, size_t n) {
    if (!r || r->busy || r->closed || (!b && n)) return H2_BAD_CALL;
    enum h2_status status = H2_OK;
    r->busy = 1;
    while (n) {
        if (r->preface < sizeof(magic) - 1) {
            --n;
            if (*b++ != magic[r->preface++]) { status = H2_PROTOCOL_ERROR; break; }
            continue;
        }
        if (!r->in_payload) {
            while (n && r->have < sizeof(r->header)) { r->header[r->have++] = *b++; --n; }
            if (r->have < sizeof(r->header)) break;
            h2_read_frame(r->header, sizeof(r->header), &r->frame);
            r->frame_status = h2_guard(r->frame.length, r->frame.type, r->frame.flags,
                                      r->frame.stream, r->max_frame, r->first, r->pending);
            if (r->frame_status != H2_OK && r->frame_status != H2_STREAM_FRAME_SIZE_ERROR) {
                status = r->frame_status;
                break;
            }
            r->pending = h2_pending(r->frame.type, r->frame.flags, r->frame.stream);
            r->first = 0;
            r->in_payload = 1;
            r->have = 0;
        }
        while (n && r->have < r->frame.length) { r->payload[r->have++] = *b++; --n; }
        if (r->have == r->frame.length) {
            if (r->frame.type <= 9) h2_on_frame(r->host, &r->frame, r->payload, r->frame_status);
            r->in_payload = 0;
            r->have = 0;
        }
    }
    r->busy = 0;
    if (status != H2_OK) r->closed = 1;
    return status;
}

enum h2_status h2_finish(struct h2_reader *r) {
    if (!r || r->busy || r->closed) return H2_BAD_CALL;
    r->closed = 1;
    return r->first || r->pending || r->have || r->in_payload ? H2_TRUNCATED : H2_OK;
}
