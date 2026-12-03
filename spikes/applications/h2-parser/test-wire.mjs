import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const module = await WebAssembly.compile(readFileSync(new URL("./h2.wasm", import.meta.url)));
assert.deepEqual(WebAssembly.Module.imports(module), [{module:"env", name:"h2_on_frame", kind:"function"}]);
let collected = [], instance;
instance = await WebAssembly.instantiate(module, {env: {
  h2_on_frame(host, ptr, payload, status) {
    const view = new DataView(instance.exports.memory.buffer);
    const get = offset => view.getUint32(ptr + offset, true);
    collected.push([get(0),get(4),get(8),get(12),status,
      Buffer.from(view.buffer, payload, get(0)).toString("hex")]);
  }
}});
const {memory,__heap_base,h2_reader_size,h2_init,h2_feed,h2_finish} = instance.exports;
const state = Number(__heap_base), storage = state + h2_reader_size(), input = storage + 16384;
if (memory.buffer.byteLength < input + 65536) memory.grow(Math.ceil((input + 65536 - memory.buffer.byteLength) / 65536));
const oracle = JSON.parse(readFileSync(new URL("./oracle.json", import.meta.url)));
let count = 0;
for (const name of ["client","server","frames"]) {
  const b = Buffer.from(oracle[name],"hex");
  const expected = [];
  let i = name === "client" ? 24 : 0;
  while (i < b.length) {
    const size = b.readUIntBE(i,3);
    expected.push([size,b[i+3],b[i+4],b.readUInt32BE(i+5)&0x7fffffff,0,b.subarray(i+9,i+9+size).toString("hex")]);
    i += size + 9;
  }
  for (let split=0; split<=b.length; split++) {
    collected = [];
    assert.equal(h2_init(state, name === "client" ? 0 : 1, 0, storage, 16384), 0);
    new Uint8Array(memory.buffer, input, b.length).set(b);
    assert.equal(h2_feed(state,input,split), 0);
    assert.equal(h2_feed(state,input+split,b.length-split), 0);
    assert.equal(h2_finish(state), 0);
    assert.deepEqual(collected, expected);
    count++;
  }
}
console.log("Bare Wasm passed:", count, "single-split positions; one host import");
