#ifndef H2_WIRE_H

#define H2_WIRE_H

#include <stdint.h>

#include <stddef.h>

struct h2_frame {
  uint32_t length;
  uint32_t type;
  uint32_t flags;
  uint32_t stream;
};
static inline int h2_read_frame(const uint8_t *b, size_t n, struct h2_frame *out) {
  if (n < 9) return 0;
  out->length = (uint32_t)b[0] * 65536 + (uint32_t)b[1] * 256 + (uint32_t)b[2];
  out->type = (uint32_t)b[3];
  out->flags = (uint32_t)b[4];
  out->stream = ((uint32_t)b[5] & 127) * 16777216 + (uint32_t)b[6] * 65536 + (uint32_t)b[7] * 256 + (uint32_t)b[8];
  return 1;
}

struct h2_priority {
  uint32_t exclusive;
  uint32_t dependency;
  uint32_t weightMinusOne;
};
static inline int h2_read_priority(const uint8_t *b, size_t n, struct h2_priority *out) {
  if (n < 5) return 0;
  out->exclusive = (((uint32_t)b[0] >> 7) & 1);
  out->dependency = ((uint32_t)b[0] & 127) * 16777216 + (uint32_t)b[1] * 65536 + (uint32_t)b[2] * 256 + (uint32_t)b[3];
  out->weightMinusOne = (uint32_t)b[4];
  return 1;
}

struct h2_setting {
  uint32_t id;
  uint32_t value;
};
static inline int h2_read_setting(const uint8_t *b, size_t n, struct h2_setting *out) {
  if (n < 6) return 0;
  out->id = (uint32_t)b[0] * 256 + (uint32_t)b[1];
  out->value = (uint32_t)b[2] * 16777216 + (uint32_t)b[3] * 65536 + (uint32_t)b[4] * 256 + (uint32_t)b[5];
  return 1;
}

struct h2_goaway {
  uint32_t lastStream;
  uint32_t errorCode;
};
static inline int h2_read_goaway(const uint8_t *b, size_t n, struct h2_goaway *out) {
  if (n < 8) return 0;
  out->lastStream = ((uint32_t)b[0] & 127) * 16777216 + (uint32_t)b[1] * 65536 + (uint32_t)b[2] * 256 + (uint32_t)b[3];
  out->errorCode = (uint32_t)b[4] * 16777216 + (uint32_t)b[5] * 65536 + (uint32_t)b[6] * 256 + (uint32_t)b[7];
  return 1;
}

struct h2_code {
  uint32_t errorCode;
};
static inline int h2_read_code(const uint8_t *b, size_t n, struct h2_code *out) {
  if (n < 4) return 0;
  out->errorCode = (uint32_t)b[0] * 16777216 + (uint32_t)b[1] * 65536 + (uint32_t)b[2] * 256 + (uint32_t)b[3];
  return 1;
}

struct h2_window {
  uint32_t increment;
};
static inline int h2_read_window(const uint8_t *b, size_t n, struct h2_window *out) {
  if (n < 4) return 0;
  out->increment = ((uint32_t)b[0] & 127) * 16777216 + (uint32_t)b[1] * 65536 + (uint32_t)b[2] * 256 + (uint32_t)b[3];
  return 1;
}

struct h2_promise {
  uint32_t promisedStream;
};
static inline int h2_read_promise(const uint8_t *b, size_t n, struct h2_promise *out) {
  if (n < 4) return 0;
  out->promisedStream = ((uint32_t)b[0] & 127) * 16777216 + (uint32_t)b[1] * 65536 + (uint32_t)b[2] * 256 + (uint32_t)b[3];
  return 1;
}

static inline int h2_guard(uint32_t length, uint32_t type, uint32_t flags, uint32_t stream, uint32_t max, int first, uint32_t pending) {
  if (first && (type != 4 || (flags & 1))) return 1;
  if (length > max) return 6;
  if (pending ? (type != 9 || stream != pending) : (type == 9)) return 1;
  switch (type) {
    case 0:
      if (!stream) return 1;
      break;
    case 1:
      if (!stream) return 1;
      break;
    case 2:
      if (!stream) return 1;
      if (length != 5) return 262;
      break;
    case 3:
      if (!stream) return 1;
      if (length != 4) return 6;
      break;
    case 4:
      if (stream) return 1;
      if (length % 6) return 6;
      if ((flags & 1) && length) return 6;
      break;
    case 5:
      if (!stream) return 1;
      if (length < 4) return 6;
      break;
    case 6:
      if (stream) return 1;
      if (length != 8) return 6;
      break;
    case 7:
      if (stream) return 1;
      if (length < 8) return 6;
      break;
    case 8:
      if (length != 4) return 6;
      break;
    case 9:
      if (!stream) return 1;
      break;
  }
  return 0;
}
static inline uint32_t h2_pending(uint32_t type, uint32_t flags, uint32_t stream) {
  return (type == 1 || type == 5 || type == 9) && !(flags & 4) ? stream : 0;
}

#endif
