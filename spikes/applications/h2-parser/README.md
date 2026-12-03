# HTTP/2 inbound parser

Use one parser per inbound direction of a connection. Specify the peer as
`client` to consume the client connection magic followed by SETTINGS, or
`server` to begin with the server's SETTINGS frame.

```js
import { H2Parser } from "./parser.mjs";

const parser = new H2Parser({
  peer: "client",
  onEvent(event) {
    if (event.type === "HEADERS") consumeFields(event.stream, event.fields);
  }
});
for await (const chunk of transport) parser.feed(chunk);
parser.finish();
```

Fields have byte-valued names and values. The JS caller can retain event data.
A complete HPACK field section produces one HEADERS or PUSH_PROMISE event
even when it spans several CONTINUATION frames. The decoder carries its
dynamic table across field sections in the same direction. DATA preserves
both application data and its flow-control byte count. PING, PRIORITY,
SETTINGS, WINDOW_UPDATE, RST_STREAM and GOAWAY have typed payloads. Unknown
frame types are skipped at valid frame boundaries.

A thrown H2Error ends input and carries a code and zero-based offset. Offsets
identify the start of the failing frame, the failing client-preface byte, or
EOF. Frame-local stream errors are events where recovery preserves connection
state. Use finish() to detect truncation. One parser accepts synchronous,
non-reentrant feed calls. An onEvent exception terminates that parser.

The frame receive limit starts at 16,384. Compressed and decoded field blocks
each default to a 1 MiB local limit. Local limits use LOCAL_LIMIT diagnostics.
Call setReceiveLimits when the endpoint's own advertised settings take effect.
Incoming SETTINGS events apply to sending in the opposite direction. A complete
endpoint also owns request/response semantics, stream lifecycle, outbound
settings acknowledgements, push-stream availability and flow-control accounting.
TLS, ALPN and transport are outside the parser.

## Build and verification

```sh
SXML=/workspace/sxml/build/release/apps/sxml ./build.sh
node test.mjs
cc -std=c99 test-native.c libh2wire.a -o /tmp/test-h2-native
/tmp/test-h2-native
nm -u libh2wire.a
```

Set ZIG to the path to a Zig executable to also regenerate h2.wasm, then run
`node test-wire.mjs`. The shipped binary uses Zig 0.14.1. The native and Wasm
libraries provide the incremental framing interface in h2.h. Supply a workspace
of at least receive_max bytes for its lifetime and implement h2_on_frame. The
callback receives borrowed frame data. The C framing API delivers individual
wire frames and frame-scope status. Payload interpretation and HPACK are
implemented in the JS parser. The bare Wasm library imports env.h2_on_frame.

wire.xml describes bit layouts, frame envelopes and field-block sequencing.
lower.xq computes per-byte loads, shifts, masks and scaling factors. emit.xq
writes the C and JS readers and envelope guards. h2.c and parser.mjs implement
the incremental drivers; hpack.mjs implements HPACK. hpack-tables.mjs contains
RFC static data distributed by python-hpack with the accompanying license.

oracle.json contains exchanges generated offline by hyper-h2 4.3.0, hyperframe
6.1.0 and hpack 4.2.0. With those packages installed,
`python oracle.py > oracle.json` regenerates the fixtures. Tests exercise every
single split position of the three exchanges, one-byte feeds on JS, HPACK
state and error cases, and exact Wasm imports and frame payloads.
