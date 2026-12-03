export function read_frame(b, o = 0) {
  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - 9) throw new RangeError('short wire record');
  return {
    length: b[o + 0] * 65536 + b[o + 1] * 256 + b[o + 2],
    type: b[o + 3],
    flags: b[o + 4],
    stream: (b[o + 5] & 127) * 16777216 + b[o + 6] * 65536 + b[o + 7] * 256 + b[o + 8],
  };
}

export function read_priority(b, o = 0) {
  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - 5) throw new RangeError('short wire record');
  return {
    exclusive: ((b[o + 0] >> 7) & 1),
    dependency: (b[o + 0] & 127) * 16777216 + b[o + 1] * 65536 + b[o + 2] * 256 + b[o + 3],
    weightMinusOne: b[o + 4],
  };
}

export function read_setting(b, o = 0) {
  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - 6) throw new RangeError('short wire record');
  return {
    id: b[o + 0] * 256 + b[o + 1],
    value: b[o + 2] * 16777216 + b[o + 3] * 65536 + b[o + 4] * 256 + b[o + 5],
  };
}

export function read_goaway(b, o = 0) {
  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - 8) throw new RangeError('short wire record');
  return {
    lastStream: (b[o + 0] & 127) * 16777216 + b[o + 1] * 65536 + b[o + 2] * 256 + b[o + 3],
    errorCode: b[o + 4] * 16777216 + b[o + 5] * 65536 + b[o + 6] * 256 + b[o + 7],
  };
}

export function read_code(b, o = 0) {
  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - 4) throw new RangeError('short wire record');
  return {
    errorCode: b[o + 0] * 16777216 + b[o + 1] * 65536 + b[o + 2] * 256 + b[o + 3],
  };
}

export function read_window(b, o = 0) {
  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - 4) throw new RangeError('short wire record');
  return {
    increment: (b[o + 0] & 127) * 16777216 + b[o + 1] * 65536 + b[o + 2] * 256 + b[o + 3],
  };
}

export function read_promise(b, o = 0) {
  if (!Number.isSafeInteger(o) || o < 0 || o > b.length - 4) throw new RangeError('short wire record');
  return {
    promisedStream: (b[o + 0] & 127) * 16777216 + b[o + 1] * 65536 + b[o + 2] * 256 + b[o + 3],
  };
}

export function h2_guard(length, type, flags, stream, max, first, pending) {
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
export function h2_pending(type, flags, stream) {
  return (type == 1 || type == 5 || type == 9) && !(flags & 4) ? stream : 0;
}

export const frameRules = {"0":{"name":"DATA","stream":"nonzero"},"1":{"name":"HEADERS","stream":"nonzero"},"2":{"name":"PRIORITY","stream":"nonzero","size":5},"3":{"name":"RST_STREAM","stream":"nonzero","size":4},"4":{"name":"SETTINGS","stream":"zero","multiple":6},"5":{"name":"PUSH_PROMISE","stream":"nonzero","min":4},"6":{"name":"PING","stream":"zero","size":8},"7":{"name":"GOAWAY","stream":"zero","min":8},"8":{"name":"WINDOW_UPDATE","stream":"any","size":4},"9":{"name":"CONTINUATION","stream":"nonzero"}};
