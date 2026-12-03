import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {parse_args} from "../../argv-example/codegen/pack.mjs";
import {H2Parser} from "../../h2-parser/parser.mjs";

globalThis.WebAssembly = undefined;
const {api:argv} = await (await import("../build/argv/js/argv.js")).instantiate({});
const {api:site} = await (await import("../build/links/js/links.js")).instantiate({});
const {api:h2} = await (await import("../build/h2/js/htwo.js")).instantiate({});
const {messageParser} = await import("../build/h2/adapters/messages.mjs");
const dispose = Symbol.dispose || Symbol.for("dispose");
const enc = new TextEncoder();
const cases = [[],["--jobs=04","-v","space here","","--","--draft"]];
const token = ["","  ","/x","名","-","--","-v","--verbose","--jobs","--jobs=04","--jobs=65","64","--jobs=４"];
for (const a of token) for (const b of token) cases.push([a,b]);
for (const words of cases) {
  const oracle = parse_args(words.map(w=>enc.encode(w)));
  const {kind,...wanted} = oracle;
  if (kind === "options") assert.deepEqual(argv.parse(words),wanted);
  else assert.throws(()=>argv.parse(words),e=>{assert.deepEqual(e.payload,wanted);return true;});
}
const a = new site.Checker(["/ok","/ok"]), b = new site.Checker(["/x"]);
const links = [{ordinal:1,href:"x#part",target:"/x"}];
assert.deepEqual(a.checkPage("/from",links),[{source:"/from",...links[0]}]);
assert.deepEqual(b.checkPage("/from",links),[]);
a[dispose](); b[dispose]();

const corpus = JSON.parse(readFileSync(new URL("../../h2-parser/oracle.json",import.meta.url)));
let splits = 0;
for (const item of ["client","server","frames"]) {
  const peer = item === "client" ? item : "server";
  const bytes = Buffer.from(corpus[item],"hex"), expected = [], envelopes = [];
  const original = new H2Parser({peer,onEvent:e=>expected.push(e)});
  original.feed(bytes); original.finish();
  for (let i=peer==="client"?24:0; i<bytes.length;) {
    const n=bytes.readUIntBE(i,3);
    envelopes.push({offset:BigInt(i),kind:bytes[i+3],flags:bytes[i+4],stream:bytes.readUInt32BE(i+5)&0x7fffffff,
      payload:Uint8Array.from(bytes.subarray(i+9,i+9+n)),status:"ok"});
    i+=9+n;
  }
  for (let split=0; split<=bytes.length; split++) {
    const p = new h2.Parser(peer);
    const left=p.feed(bytes.subarray(0,split)),right=p.feed(bytes.subarray(split));
    assert.equal(left.status,"ok"); assert.equal(right.status,"ok");
    assert.deepEqual([...left.frames,...right.frames],envelopes);
    assert.equal(p.finish(),"ok"); p[dispose](); splits++;
  }
  const got=[];
  const message = await messageParser({peer,onEvent:e=>got.push(e)});
  for (const byte of bytes) message.feed(Uint8Array.of(byte));
  message.finish(); assert.deepEqual(got,expected);
}
const p=new h2.Parser("server");
const mixed=p.feed(Uint8Array.of(0,0,0,4,0,0,0,0,0, 0,0,0,6,0,0,0,0,0));
assert.equal(mixed.frames.length,1); assert.equal(mixed.status,"frame-size-error"); assert.equal(mixed.offset,9n);
p[dispose]();
assert.deepEqual(h2.readHeader(Uint8Array.of(0,0)),{tag:"need-more",val:7});
assert.deepEqual(h2.readHeader(Uint8Array.of(0,0,8,6,0,128,0,0,3)),{tag:"ready",val:{length:8,kind:6,flags:0,stream:3}});
console.log(`${cases.length} argv cases; isolated link resources; ${splits} H2 splits; bytewise HPACK events. JS passed without WebAssembly.`);
