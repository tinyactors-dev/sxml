import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
const [out, native] = process.argv.slice(2);
const app = await import(pathToFileURL(out+'/app.mjs'));
const input = new Map([['__proto__', []], ['𐐷', [3,4]], ['constructor', [7]]]);
const expected = new Map([...input, ['added', [3,9]]]);
const result = app.run(input);
if(native==='arena') assert.deepEqual(result, expected);
else {
  assert.equal(Object.getPrototypeOf(result),null);
  assert.deepEqual(new Map(Object.entries(result)),expected);
}
assert.throws(()=>app.run(new Map([[1,[1]]])),TypeError);
const module = new WebAssembly.Module(readFileSync(out+'/app.wasm'));
const host = native==='host';
assert.deepEqual(WebAssembly.Module.imports(module).map(x=>[x.module,x.name]).sort(),
                 host?[['env','app_map_create'],['env','app_map_entries']]:[]);
let table,published;
const instance = new WebAssembly.Instance(module,{env:{
  app_map_entries(base,capacity,handle){assert.equal(handle,77);return table;},
  app_map_create(base,capacity,entries){published=entries;return 99;}
}});
const e=instance.exports, base=e.__heap_base.value;
e.memory.grow(1);
const p=new Uint32Array(e.memory.buffer,base), boundary=app.codec(app.contract,p);
assert.ok(e.app_init(base,p.length));
table=boundary.put(app.contract.input,input);
const r=e.app_run(base,p.length,host?77:table);
assert.equal(p[1],0);
if(host) assert.equal(r,99);
const decoded=boundary.get(app.contract.output,host?published:r);
assert.deepEqual(host?new Map(Object.entries(decoded)):decoded,expected);

if(host){
  const adapters={
    create(words,entries){table=entries;return 77;},
    entries(words,handle){assert.equal(handle,99);return published;}
  };
  const runner=app.createRunner({maps:adapters,maxMemoryMiB:8},instance);
  assert.deepEqual(new Map(Object.entries(runner.run(input))),expected);
}
