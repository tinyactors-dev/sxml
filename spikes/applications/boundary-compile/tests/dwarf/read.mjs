// Example JS host plus a line-oriented trace used for differential testing.
import fs from 'node:fs';
import {pathToFileURL} from 'node:url';
const wasm = process.argv[4] === "wasm";
if (!wasm) globalThis.WebAssembly = undefined;
const {instantiate} = await import(pathToFileURL(process.argv[2]));
const parts = ['info','abbrev','strings','line-strings'];
const kinds = ['unsigned','signed','address','unit-ref','section-offset','flag','text','block'];
const fixture = JSON.parse(fs.readFileSync(process.argv[3]));
const sections = parts.map(p => Uint8Array.from(fixture.sections[p.replace('-','_')]));
const source = {
  size(_,part) {
    const n = sections[parts.indexOf(part)].length + (part === 'strings' ? fixture.stringBase || 0 : 0);
    return {low:n >>> 0, high:Math.floor(n/2**32)};
  },
  readAt(_,part,offset,count) {
    if (fixture.shortRead) return new Uint8Array();
    const data = sections[parts.indexOf(part)];
    const start = offset.high * 2**32 + offset.low - (part === 'strings' ? fixture.stringBase || 0 : 0);
    if (start < 0 || count > data.length - start) throw Error('out-of-range host request');
    return data.subarray(start,start+count);
  }
};
const imports = {'examples:debuginfo/sections':source};
const {api} = wasm ? await instantiate(name => WebAssembly.compile(fs.readFileSync(new URL(name,pathToFileURL(process.argv[2])))),imports) : await instantiate(imports);
const reader = new api.Reader(1,fixture.order);
const line = (...words) => console.log(words.join(' '));
try {
  while (true) {
    const event = reader.next();
    if (!event) { if (reader.next() !== undefined) throw Error('unstable EOF'); line('done'); break; }
    const v = event.val;
    switch (event.tag) {
      case 'start-unit': line('unit',v.offset,v.end,v.abbrevOffset,v.offsetSize,v.addressSize); break;
      case 'start-entry': line('entry',v.offset,v.code,v.tag,Number(v.children)); break;
      case 'attr': {
        const {tag,val} = v.data;
        const words = tag === 'text' || tag === 'block' ? [parts.indexOf(val.part),val.offset,val.length]
            : [tag === 'flag' ? Number(val) : val];
        line('attr',v.name,v.form,kinds.indexOf(tag),...words);
        break;
      }
      default: line(event.tag.replace('-','_'));
    }
  }
} catch (error) {
  if (!error.payload) throw error;
  const {part,offset,why} = error.payload;
  line('error',parts.indexOf(part),offset,why.replaceAll('-','_'));
  let again;
  try { reader.next(); } catch (e) { again = e.payload; }
  if (again?.offset !== offset || again?.why !== why || again?.part !== part) throw Error('unstable diagnostic');
} finally { reader[Symbol.dispose](); }
