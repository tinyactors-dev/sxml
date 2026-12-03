import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
const dir=process.argv[2], app=await import(pathToFileURL(join(dir,"app.mjs")));
const module=new WebAssembly.Module(readFileSync(join(dir,"app.wasm")));
assert.deepEqual(WebAssembly.Module.imports(module),[]);
for(const wasm of [false,true]){
  const run=options => app.createRunner(options,wasm?new WebAssembly.Instance(module,{}):undefined);
  assert.deepEqual(run({now:null}).run(0),["missing clock"]);
  const before=Date.now();
  const result=run({}).run(0);
  assert.ok(Date.parse(result[0])>=before && Date.parse(result[0])<=Date.now());
  let calls=0;
  const replay=run({now:() => ++calls});
  assert.equal(replay.run(0)[0],"1970-01-01T00:00:00.001Z");
  assert.equal(replay.run(0)[0],"1970-01-01T00:00:00.002Z");
  assert.equal(calls,2);
  assert.throws(()=>run({now:2n**63n}).run(0),RangeError);
}
