import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve,join} from "node:path";
import {pathToFileURL} from "node:url";
import {parse_args} from "../../../argv-example/codegen/pack.mjs";
const build=resolve(process.argv[2]);
const cases=JSON.parse(readFileSync(0,'utf8'));
const argv=await import(pathToFileURL(join(build,"argv/app.mjs")));
const enc=new TextEncoder();
for(const words of [...cases.argv,Array(20000).fill("-v")]){
  const expected=parse_args(words.map(w=>enc.encode(w))), r=argv.run(words,524288);
  if(expected.kind==="diagnostic") assert.deepEqual({kind:"diagnostic",code:r.code,word:r.word,offset:r.offset},expected);
  else assert.deepEqual([r.code,r.verbose,r.jobs,r.files],["",expected.verbose,expected.jobs,[...expected.files]]);
}
const citations=await import(pathToFileURL(join(build,"citations/app.mjs")));
const {instantiate}=await import("../../../boundary-compile/build/citations/js/citations.js");
const {catalog}=await instantiate({});
for(const article of cases.citations){
  const bib=new catalog.Bibliography();
  try {
    assert.deepEqual(citations.run(article),[...bib.define(article.definitions),...bib.resolve(article.citations)]);
  } finally {bib[Symbol.dispose]();}
}
console.log("argv and citations agree with the independent earlier artifacts, including a 20,000-word invocation");
