#ifndef H2_H
#define H2_H
#include "wire.h"

enum h2_status { H2_OK, H2_PROTOCOL_ERROR, H2_FRAME_SIZE_ERROR = 6,
                 H2_TRUNCATED = 256, H2_STREAM_FRAME_SIZE_ERROR = 262, H2_BAD_CALL = 512 };
enum h2_peer { H2_CLIENT, H2_SERVER };
/* Implement this symbol in the host. Payload and frame are borrowed during the call.
   Wire events include individual CONTINUATION frames. See parser.mjs for HPACK/field events. */
#if defined(__wasm__)
__attribute__((import_module("env"), import_name("h2_on_frame")))
#endif
void h2_on_frame(void *host, const struct h2_frame *frame, const uint8_t *payload,
                 enum h2_status frame_status);
struct h2_reader {
    void *host;
    uint8_t *payload;
    uint32_t max_frame, have, pending;
    unsigned preface, first, in_payload, busy, closed;
    enum h2_status frame_status;
    uint8_t header[9];
    struct h2_frame frame;
};
size_t h2_reader_size(void);
enum h2_status h2_init(struct h2_reader *r, enum h2_peer peer, void *host,
                       uint8_t *workspace, uint32_t receive_max);
enum h2_status h2_feed(struct h2_reader *r, const uint8_t *bytes, size_t count);
enum h2_status h2_finish(struct h2_reader *r);
#endif
