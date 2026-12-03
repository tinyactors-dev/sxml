import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve,join} from "node:path";
import {pathToFileURL} from "node:url";
const build=resolve(process.argv[2]);
const app=await import(pathToFileURL(join(build,"app.mjs")));
const wasm=new WebAssembly.Module(readFileSync(join(build,"app.wasm")));
assert.deepEqual(WebAssembly.Module.imports(wasm),[]);
const mib=1024**2, text="x".repeat(570000);
const payload={kind:"str",text,num:0,items:[],keys:[]};
const initial={phase:"new",pc:1,fuel:10000,quota:8,ticket:0,reason:"",name:"",value:{...payload,text:"",kind:"null"},stack:[],locals:[],scopes:[],loops:[]};
const req={signal:"start",ticket:0,source:"return input;",value:payload,session:{program:[],state:initial}};
for(const target of ["js","wasm"]){
  const fresh=(options)=>app.createRunner(options,target==="wasm"?new WebAssembly.Instance(wasm,{}):undefined);
  const a=fresh({maxMemoryMiB:8}),b=fresh({maxMemoryMiB:2});
  assert.equal(a.memoryBytes,2*mib);
  assert.throws(()=>b.run(req),e=>e.code===2);
  assert.equal(b.memoryBytes,2*mib);
  const s=a.run(req).state;
  assert.equal(s.phase,"done");assert.equal(s.value.text,text);assert.equal(a.memoryBytes,4*mib);
  assert.equal(fresh({initialMemoryMiB:3,maxMemoryMiB:3}).memoryBytes,3*mib);
  assert.throws(()=>fresh({maxMemoryMiB:9}),RangeError);
}
const e=new WebAssembly.Instance(wasm,{}).exports;
assert.equal(e.memory.buffer.byteLength,2*mib);
e.memory.grow(96);assert.equal(e.memory.buffer.byteLength,8*mib);
assert.throws(()=>e.memory.grow(1),RangeError);
console.log("JS and Wasm sessions respected independent 2–8 MiB arena caps and grew on demand");
