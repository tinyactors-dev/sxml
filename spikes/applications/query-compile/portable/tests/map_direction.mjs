import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';

const [out,direction]=process.argv.slice(2);
const app=await import(pathToFileURL(out+'/app.mjs'));
const module=new WebAssembly.Module(readFileSync(out+'/app.wasm'));
const expected={input:['app_map_entries'],output:['app_map_create'],unused:[]}[direction];
assert.deepEqual(app.contract.maps.imports,expected);
assert.deepEqual(WebAssembly.Module.imports(module).map(x=>x.name),expected);
let table;
const instance=new WebAssembly.Instance(module,{env:{
  app_map_entries(base,capacity,handle){assert.equal(handle,17);return table;},
  app_map_create(base,capacity,entries){table=entries;return 23;}
}});
const options={};
if(direction==='input')options.maps={create(words,entries){table=entries;return 17;}};
if(direction==='output')options.maps={entries(words,handle){assert.equal(handle,23);return table;}};
if(expected.length)assert.throws(()=>app.createRunner({},instance),TypeError);
const runner=app.createRunner(options,instance);
const input=direction==='input'?new Map([['x',4],['y',6]]):7;
const result=direction==='input'?2:direction==='output'?new Map([['answer',7]]):7;
assert.deepEqual(runner.run(input),result);
