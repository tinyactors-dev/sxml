import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {pathToFileURL} from "node:url";
const [file, fixture, mode] = process.argv.slice(2);
if (mode === "js") globalThis.WebAssembly = undefined;
const url = pathToFileURL(file);
const {instantiate} = await import(url);
const world = mode === "js" ? await instantiate({}) :
  await instantiate(name => WebAssembly.compile(readFileSync(new URL(name,url))), {});
const cases = JSON.parse(readFileSync(fixture));
for (const sequence of cases) {
  const index = world.catalog ? new world.catalog.Bibliography() : new world.api.Checker(sequence.keys);
  try {
    for (const call of sequence.calls) {
      const actual = call.method === "check-page" ? index.checkPage(call.source,call.items) : index[call.method](call.items);
      assert.deepEqual(actual,call.expected);
    }
  } finally { index[Symbol.dispose](); }
}
