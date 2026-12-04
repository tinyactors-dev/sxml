import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {catalog,program} from "../demo.mjs";
import {execute} from "../portable/host.mjs";

const output = process.argv[2] ? pathToFileURL(resolve(process.argv[2]) + "/") : new URL("../build/compiled/",import.meta.url);
const {createRunner} = await import(new URL("app.mjs",output));
const module = new WebAssembly.Module(readFileSync(new URL("app.wasm",output)));
assert.deepEqual(WebAssembly.Module.imports(module),[]);
for (const target of ["js","wasm"]) {
  const runner = createRunner({maxMemoryMiB:8}, target === "wasm" ? new WebAssembly.Instance(module,{}) : undefined);
  const trace = [];
  const tools = catalog(trace);
  const denied = await execute(runner,program,{withdrawnRelease:"r17"},{tools});
  assert.equal(denied.code,"denied");
  assert.deepEqual(trace,[]);
  const event = await execute(runner,program,{withdrawnRelease:"r17"},{tools,authorize:()=>true});
  assert.deepEqual(trace,["listDeployments","getOwners"]);
  assert.equal(event.tag,"done");
  assert.deepEqual(event.value,[{service:"billing",owner:"payments"},{service:"queue",owner:"platform"}]);

  let calls = 0;
  const probe = {accepts:()=>false, returns:()=>false, run:()=>{ calls++; return {}; }};
  const request = () => execute(runner,"return await tools.probe(input);",{},
                                {tools:new Map([["probe",probe]]),authorize:()=>true});
  assert.equal((await request()).code,"denied");
  assert.equal(calls,0);
  probe.accepts = () => true;
  assert.equal((await request()).code,"denied");
  assert.equal(calls,1);
}
console.log("The compiled JS and Wasm evaluators passed the deployment and tool-denial cases");
