import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {H2Parser as ReferenceParser,H2Error} from "./parser.mjs";
import {read_frame} from "./wire.mjs";
const oracle = JSON.parse(readFileSync(new URL("./oracle.json", import.meta.url)));
const bytes = hex => Uint8Array.from(Buffer.from(hex, "hex"));
const hex = data => Buffer.from(data).toString("hex");
const fields = event => event.fields.map(f => [hex(f.name),hex(f.value)]);
export function suite(H2Parser=ReferenceParser) {
function parse(peer, chunks, options = {}) {
  const events = [];
  const parser = new H2Parser({peer,onEvent:e=>events.push(e),...options});
  for (const chunk of chunks) parser.feed(chunk);
  parser.finish();
  return events;
}
function frame(type, flags, stream, payload = []) {
  const n = payload.length;
  return Uint8Array.of(n >>> 16, n >>> 8, n, type, flags,
                       stream >>> 24, stream >>> 16, stream >>> 8, stream, ...payload);
}
const settings = frame(4,0,0);
let splits = 0;
for (const name of ["client","server","frames"]) {
  const peer = name === "client" ? "client" : "server";
  const input = bytes(oracle[name]);
  const expected = parse(peer,[input]);
  if (name === "client") {
    assert.deepEqual(expected.map(e=>e.type), ["SETTINGS","HEADERS","HEADERS"]);
    for (const event of expected.slice(1)) assert.deepEqual(fields(event), oracle.request);
  } else if (name === "server") {
    assert.deepEqual(fields(expected[2]), oracle.response);
    assert.deepEqual(expected.at(-1).data, bytes("68656c6c6f"));
  } else {
    assert.deepEqual(expected.map(e=>e.type), ["SETTINGS","HEADERS","PRIORITY","PING","WINDOW_UPDATE","DATA","RST_STREAM","PUSH_PROMISE","GOAWAY"]);
    assert.deepEqual(expected[0].settings, [{id:1,value:2048},{id:0xee,value:38797}]);
    assert.deepEqual(fields(expected[1]), oracle.fields);
    assert.deepEqual(expected[1].priority, {exclusive:true,dependency:0,weight:256});
    assert.equal(expected[1].endStream, true);
    assert.deepEqual(expected[2],{type:"PRIORITY",stream:3,exclusive:false,dependency:1,weight:32});
    assert.equal(hex(expected[3].opaque), "3132333435363738");
    assert.equal(expected[4].increment, 0x7fffffff);
    assert.equal(expected[5].flowBytes, 10);
    assert.equal(hex(expected[5].data), "616263646566");
    assert.equal(expected[6].errorCode, 8);
    assert.equal(expected[7].promisedStream, 2);
    assert.deepEqual(fields(expected[7]),oracle.request);
    assert.equal(hex(expected[8].debug), "627965");
  }
  for (let i=0; i<=input.length; i++) {
    assert.deepEqual(parse(peer,[input.subarray(0,i),input.subarray(i)]), expected);
    splits++;
  }
  assert.deepEqual(parse(peer,Array.from(input, x=>Uint8Array.of(x))), expected);
}
const stories = parse("server", [settings, ...oracle.stories.map((s, i) =>
  frame(1, 4, i * 2 + 1, bytes(s.block)))]);
for (const [i, story] of oracle.stories.entries()) {
  assert.deepEqual(fields(stories[i + 1]), story.fields);
  assert.equal(stories[i + 1].fields.at(-1).sensitive, true);
}
function fails(code, chunks, options = {}) {
  assert.throws(() => parse("server",chunks,options), e=>e instanceof H2Error && e.code === code);
}
fails("PROTOCOL_ERROR",[frame(6,0,0,Array(8).fill(0))]);
fails("PROTOCOL_ERROR",[frame(4,1,0)]);
fails("TRUNCATED",[settings,frame(1,0,1,[0x82])]);
fails("TRUNCATED",[settings,frame(0,0,1,[1]).subarray(0,9)]);
fails("TRUNCATED",[settings,Uint8Array.of(0)]);
fails("FRAME_SIZE_ERROR",[settings,frame(6,0,0)]);
fails("FRAME_SIZE_ERROR",[settings,frame(4,1,0,Array(6).fill(0))]);
fails("PROTOCOL_ERROR",[settings,frame(0,8,1,[1])]);
fails("PROTOCOL_ERROR",[settings,frame(9,4,1)]);
fails("PROTOCOL_ERROR",[settings,frame(1,0,1),frame(9,4,3)]);
fails("PROTOCOL_ERROR",[settings,frame(1,0,1),frame(234,0,0)]);
fails("PROTOCOL_ERROR",[settings,frame(8,0,0,[0,0,0,0])]);
fails("FLOW_CONTROL_ERROR",[settings,frame(4,0,0,[0,4,128,0,0,0])]);
fails("PROTOCOL_ERROR",[settings,frame(4,0,0,[0,2,0,0,0,1])]);
fails("FRAME_SIZE_ERROR",[settings,Uint8Array.of(0,64,1,0,0,0,0,0,1)]);
fails("COMPRESSION_ERROR",[settings,frame(1,4,1,[0x80])]); // index zero
fails("COMPRESSION_ERROR",[settings,frame(1,4,1,[0,0x81,0,0])]); // padding
fails("COMPRESSION_ERROR",[settings,frame(1,4,1,[0,0x84,255,255,255,255,0])]); // EOS
fails("LOCAL_LIMIT",[settings,frame(1,4,1,[0x82])],{maxListBytes:1});
fails("LOCAL_LIMIT",[settings,frame(1,0,1,[0x82]),frame(9,4,1,[0x84])],{maxBlockBytes:1});
assert.equal(parse("server",[settings,frame(202,0,0,[1,2]),frame(8,0,1,[0,0,0,0])]).at(-1).type,"STREAM_ERROR");
assert.deepEqual(parse("server",[settings,frame(2,0,3)]).at(-1), {type:"STREAM_ERROR",stream:3,code:"FRAME_SIZE_ERROR"});
assert.equal(read_frame(frame(1,2,0x80000007)).stream,7);
assert.equal(parse("server",[settings,frame(1,4,1,[0x10,1,120,1,121])]).at(-1).fields[0].sensitive,true);
assert.deepEqual(parse("server",[settings,frame(4,0,0,[238,238,255,255,255,255])]).at(-1).settings,
                 [{id:0xeeee,value:0xffffffff}]);
const endpoint = new H2Parser({peer:"server",onEvent(){}});
endpoint.feed(settings);
endpoint.setReceiveLimits({tableSize:0});
endpoint.feed(frame(1,4,1,[0x20,0x82]));
endpoint.finish();
const terminal = new H2Parser({peer:"client",onEvent(){}});
assert.throws(()=>terminal.feed(bytes("00")), H2Error);
assert.throws(()=>terminal.feed(bytes("00")), /closed/);
console.log("JS passed:", splits, "single-split positions, bytewise delivery, HPACK fields and framing/error cases");
}
if (import.meta.main) suite();
