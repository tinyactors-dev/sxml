import {read_frame, read_priority, read_setting, read_goaway, read_code, read_window, read_promise, frameRules, h2_guard, h2_pending} from "./wire.mjs";
import {Decoder} from "./hpack.mjs";

const magic = new TextEncoder().encode("PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n");
export class H2Error extends Error {
  constructor(code, offset, message) {
    super(message);
    this.code = code;
    this.offset = offset;
  }
}
function bounded(n, lo, hi) {
  if (!Number.isInteger(n) || n < lo || n > hi) throw new RangeError("limit out of range");
  return n;
}
function priority(b, off) {
  const {exclusive, dependency, weightMinusOne} = read_priority(b, off);
  return {exclusive: Boolean(exclusive), dependency, weight: weightMinusOne + 1};
}

// One ordered inbound direction, starting at its connection preface.
export class H2Parser {
  constructor({peer, onEvent, maxBlockBytes = 1 << 20, maxListBytes = 1 << 20}) {
    if (!["client","server"].includes(peer) || typeof onEvent !== "function") throw new TypeError("expected peer and onEvent");
    this.peer = peer;
    this.emit = onEvent;
    this.maxBlock = bounded(maxBlockBytes, 0, 0xffffffff);
    this.decoder = new Decoder(bounded(maxListBytes, 0, 0xffffffff));
    this.receiveMax = 16384;
    this.pushEnabled = true;
    this.preface = peer === "client" ? 0 : magic.length;
    this.first = true;
    this.header = new Uint8Array(9);
    this.have = 0;
    this.frame = null;
    this.payload = null;
    this.block = null;
    this.offset = 0;
    this.start = 0;
    this.closed = false;
    this.busy = false;
  }
  // Apply local receive settings when the surrounding connection makes them effective.
  setReceiveLimits({frameSize, tableSize, enablePush}) {
    if (frameSize !== undefined) this.receiveMax = bounded(frameSize, 16384, 0xffffff);
    if (tableSize !== undefined) this.decoder.setAllowed(bounded(tableSize, 0, 0xffffffff));
    if (enablePush !== undefined) {
      if (typeof enablePush !== "boolean") throw new TypeError("enablePush must be boolean");
      this.pushEnabled = enablePush;
    }
  }
  fail(code, message) { throw new H2Error(code, this.start, message); }
  feed(chunk) {
    if (!(chunk instanceof Uint8Array)) throw new TypeError("expected Uint8Array");
    if (this.closed || this.busy) throw Error("parser closed or busy");
    this.busy = true;
    try {
      let i = 0;
      while (i < chunk.length) {
        if (this.preface < magic.length) {
          this.start = this.offset++;
          if (chunk[i++] !== magic[this.preface++]) this.fail("PROTOCOL_ERROR", "invalid client preface");
          continue;
        }
        if (!this.frame) {
          if (!this.have) this.start = this.offset;
          const n = Math.min(9 - this.have, chunk.length - i);
          this.header.set(chunk.subarray(i, i + n), this.have);
          this.have += n; i += n; this.offset += n;
          if (this.have < 9) continue;
          this.frame = read_frame(this.header);
          this.begin(this.frame);
          this.have = 0;
          this.payload = new Uint8Array(this.frame.length);
        }
        const n = Math.min(this.frame.length - this.have, chunk.length - i);
        this.payload.set(chunk.subarray(i, i + n), this.have);
        this.have += n; i += n; this.offset += n;
        if (this.have === this.frame.length) {
          this.complete(this.frame, this.payload);
          this.have = 0;
          this.frame = this.payload = null;
        }
      }
    } catch (e) {
      this.closed = true;
      throw e;
    } finally { this.busy = false; }
  }
  begin({length, type, flags, stream}) {
    const status = h2_guard(length, type, flags, stream, this.receiveMax, this.first, this.pending ?? 0);
    if (status === 1) this.fail("PROTOCOL_ERROR", "invalid stream, preface, or field-block sequence");
    if (status === 6) this.fail("FRAME_SIZE_ERROR", "invalid frame size");
    this.pending = h2_pending(type, flags, stream);
    this.streamSizeError = status === 262;
    this.first = false;
  }
  complete({type, flags, stream, length}, b) {
    const rule = frameRules[type];
    if (!rule) return; // RFC 9113 requires unknown frame types to be ignored.
    const e = {type: rule.name, stream};
    let pos = 0, end = length;
    if ((type === 0 || type === 1 || type === 5) && (flags & 8)) {
      if (!length || b[0] >= length) this.fail("PROTOCOL_ERROR", "invalid padding");
      end -= b[pos++];
    }
    switch (type) {
      case 0:
        this.emit({...e, data: b.subarray(pos, end), endStream: Boolean(flags & 1), flowBytes: length});
        return;
      case 1:
      case 5:
        if (type === 1) {
          e.endStream = Boolean(flags & 1);
          if (flags & 32) {
            if (end - pos < 5) this.fail("FRAME_SIZE_ERROR", "short priority prefix");
            e.priority = priority(b, pos);
            pos += 5;
          }
        } else {
          if (this.peer !== "server" || !this.pushEnabled) this.fail("PROTOCOL_ERROR", "peer cannot push");
          if (end - pos < 4) this.fail("FRAME_SIZE_ERROR", "short promise");
          Object.assign(e, read_promise(b, pos));
          if (!e.promisedStream || (e.promisedStream & 1)) this.fail("PROTOCOL_ERROR", "invalid promised stream");
          pos += 4;
        }
        this.block = {event:e, bytes:new Uint8Array(0), used:0};
        this.fragment(b.subarray(pos, end), flags);
        return;
      case 2:
        if (this.streamSizeError) this.emit({type:"STREAM_ERROR", stream, code:"FRAME_SIZE_ERROR"});
        else this.emit({...e, ...priority(b, 0)});
        return;
      case 3: this.emit({...e, ...read_code(b)}); return;
      case 4: {
        const settings = [];
        for (let i = 0; i < length; i += 6) {
          const s = read_setting(b, i);
          if (s.id === 2 && (s.value > 1 || (this.peer === "server" && s.value === 1)))
            this.fail("PROTOCOL_ERROR", "invalid push setting");
          if (s.id === 4 && s.value > 0x7fffffff) this.fail("FLOW_CONTROL_ERROR", "invalid initial window");
          if (s.id === 5 && (s.value < 16384 || s.value > 0xffffff)) this.fail("PROTOCOL_ERROR", "invalid frame size setting");
          settings.push(s);
        }
        this.emit({...e, ack:Boolean(flags & 1), settings}); return;
      }
      case 6: this.emit({...e, ack:Boolean(flags & 1), opaque:b}); return;
      case 7: this.emit({...e, ...read_goaway(b), debug:b.subarray(8)}); return;
      case 8: {
        const {increment} = read_window(b);
        if (increment) this.emit({...e, increment});
        else if (stream) this.emit({type:"STREAM_ERROR", stream, code:"PROTOCOL_ERROR"});
        else this.fail("PROTOCOL_ERROR", "zero connection window increment");
        return;
      }
      case 9: this.fragment(b, flags); return;
    }
  }
  fragment(bytes, flags) {
    const block = this.block;
    const total = block.used + bytes.length;
    if (total > this.maxBlock) this.fail("LOCAL_LIMIT", "compressed field-block limit");
    if (block.used || !(flags & 4)) {
      if (total > block.bytes.length) {
        const next = new Uint8Array(Math.min(this.maxBlock, Math.max(total, block.bytes.length * 2)));
        next.set(block.bytes);
        block.bytes = next;
      }
      block.bytes.set(bytes, block.used);
      block.used = total;
      bytes = block.bytes.subarray(0, total);
    }
    if (!(flags & 4)) return;
    try { block.event.fields = this.decoder.decode(bytes); }
    catch (e) { this.fail(e instanceof RangeError ? "LOCAL_LIMIT" : "COMPRESSION_ERROR", e.message); }
    this.block = null;
    this.emit(block.event);
  }
  finish() {
    if (this.busy || this.closed) throw Error("parser closed or busy");
    this.closed = true;
    if (this.preface < magic.length || this.first || this.frame || this.have || this.block)
      throw new H2Error("TRUNCATED", this.offset, "incomplete HTTP/2 input at end of stream");
  }
}
