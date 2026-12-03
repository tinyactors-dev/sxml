// Public JS composition. The WIT resource owns framing; the codec owns HPACK state.
import {instantiate} from "../js/htwo.js";
import {H2Parser, H2Error} from "./protocol/parser.mjs";

export async function messageParser(options) {
  const {api} = await instantiate({});
  const wire = new api.Parser(options.peer);
  const codec = new H2Parser(options);
  let total = 0, closed = false, busy = false;
  function close() {
    if (!closed) wire[Symbol.dispose || Symbol.for("dispose")]();
    closed = true;
  }
  return {
    feed(chunk) {
      if (closed || busy) throw Error("parser closed or busy");
      busy = true;
      try {
        const batch = wire.feed(chunk);
        total += chunk.length;
        for (const f of batch.frames) {
          codec.start = Number(f.offset);
          codec.streamSizeError = f.status === "stream-frame-size-error";
          codec.complete({type:f.kind, flags:f.flags, stream:f.stream, length:f.payload.length}, f.payload);
        }
        if (batch.status !== "ok") {
          throw new H2Error(batch.status.toUpperCase().replaceAll("-","_"), Number(batch.offset), "frame error");
        }
      } catch (e) { close(); throw e; }
      finally { busy = false; }
    },
    setReceiveLimits(options) {
      if (closed || busy) throw Error("set limits between feed calls");
      codec.setReceiveLimits(options);
      if (options.frameSize !== undefined && wire.setFrameLimit(options.frameSize) !== "ok") throw Error("invalid frame limit");
    },
    finish() {
      if (closed || busy) throw Error("parser closed or busy");
      try {
        const status = wire.finish();
        if (status !== "ok") throw new H2Error(status.toUpperCase().replaceAll("-","_"),total,"end of stream");
      } finally { close(); }
    },
    [Symbol.dispose || Symbol.for("dispose")]() {
      if (busy) throw Error("parser busy");
      close();
    }
  };
}
