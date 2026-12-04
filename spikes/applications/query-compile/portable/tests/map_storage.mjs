import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {resolve,join} from 'node:path';
import {pathToFileURL} from 'node:url';

const [folder,native='host-table',js='host-table',expected='26']=process.argv.slice(2);
const out=resolve(folder), result=Number(expected);
const W=globalThis.WebAssembly;
globalThis.WebAssembly=undefined;
const app=await import(pathToFileURL(join(out,'app.mjs')));
let calls=0;
const options={maps:{store(words,entries){
  const next=words[0], size=words[entries];
  assert.ok(next+size+1<=words.length);
  words[0]+=size+1;
  words[next]=size;
  for(let i=0;i<size;i++)words[next+i+1]=words[entries+size-i];
  ++calls;
  return next;
}}};
if(js==='host-table'){
  assert.deepEqual(app.contract.maps.javascriptImports,['store']);
  assert.throws(()=>app.run(7),/maps.store/);
  for(const invalid of [
    ()=>-1,
    words=>words[0],
    (words,entries)=>{words[0]--;return entries;},
    (words,entries)=>{words[0]=words.length+1;return entries;},
    (words,entries)=>{words[entries]++;return entries;}
  ]) assert.throws(()=>app.run(7,65536,{maps:{store:invalid}}),e=>e.code===1);
  assert.throws(()=>app.run(7,65536,{maps:{store(words){words[1]=117;return 0;}}}),e=>e.code===117);
} else assert.equal(app.run(7),result);
assert.equal(app.run(7,65536,options),result);
assert.equal(app.createRunner(options).run(7),result);
assert.ok(js==='host-table' ? calls>=6 : calls===0);
globalThis.WebAssembly=W;
const mod=new W.Module(readFileSync(join(out,'app.wasm')));
const useNative=native==='host-table';
assert.deepEqual(W.Module.imports(mod),useNative ? [{module:'env',name:'app_map_store',kind:'function'}] : []);
calls=0;
const instance=new W.Instance(mod,{env:{app_map_store(base,capacity,entries){
  return options.maps.store(new Uint32Array(instance.exports.memory.buffer,base,capacity),entries);
}}});
assert.equal(app.createRunner({},instance).run(7),result);
assert.ok(useNative ? calls>=3 : calls===0);
