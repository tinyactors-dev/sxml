// Host adapter for a linked ELF executable or shared library.
import {execFileSync} from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {instantiate} from '../build/dwarf/js/dwarf.js';

function elfOrder(file) {
  const fd = fs.openSync(file,'r');
  const header = Buffer.alloc(18);
  try {
    if (fs.readSync(fd,header,0,18,0) !== 18 || header.readUInt32BE(0) !== 0x7f454c46)
      throw Error('Expected an ELF object');
  } finally { fs.closeSync(fd); }
  if (![1,2].includes(header[5])) throw Error('Unsupported ELF byte order');
  const little = header[5] === 1;
  const type = little ? header.readUInt16LE(16) : header.readUInt16BE(16);
  if (![2,3].includes(type)) throw Error('Link the object first so debug relocations are applied');
  return little ? 'little' : 'big';
}

const file = path.resolve(process.argv[2]);
const order = elfOrder(file);
const work = fs.mkdtempSync(path.join(os.tmpdir(),'dwarf-names-'));
const sections = new Map();
try {
  const expanded = path.join(work,'expanded');
  execFileSync('objcopy',['--decompress-debug-sections',file,expanded],{stdio:'inherit'});
  const names = {info:'info',abbrev:'abbrev',strings:'str','line-strings':'line_str'};
  const dumps = Object.entries(names).flatMap(([part,name]) =>
    ['--dump-section',`.debug_${name}=${path.join(work,part)}`]);
  execFileSync('objcopy',[...dumps,expanded,path.join(work,'copy')],{stdio:'inherit'});
  for (const part of Object.keys(names)) {
    const sectionFile = path.join(work,part);
    if (fs.existsSync(sectionFile)) {
      const fd = fs.openSync(sectionFile,'r');
      sections.set(part,{fd,size:fs.fstatSync(fd,{bigint:true}).size});
    }
  }
  function slice(part,offset,n) {
    const section = sections.get(part);
    if (!section || offset + BigInt(n) > section.size) throw Error('Invalid section span');
    const buf = Buffer.alloc(n);
    const count = fs.readSync(section.fd,buf,0,n,offset);
    return buf.subarray(0,count);
  }
  const host = {
    size(_,part) {
      const size = sections.get(part)?.size ?? 0n;
      return {low:Number(size & 0xffffffffn),high:Number(size >> 32n)};
    },
    readAt(_,part,offset,count) {
      return slice(part,(BigInt(offset.high) << 32n) + BigInt(offset.low),count);
    }
  };
  const {api} = await instantiate({'examples:debuginfo/sections':host});
  const reader = new api.Reader(0,order);
  let tag;
  try {
    for (let e; (e = reader.next());) {
      if (e.tag === 'start-entry') tag = e.val.tag;
      if (e.tag !== 'attr' || e.val.name !== 3n || e.val.data.tag !== 'text') continue;
      if (tag !== 0x2en && tag !== 0x05n) continue;
      const {part,offset,length} = e.val.data.val;
      const name = slice(part,offset,Number(length)).toString('utf8');
      console.log(tag === 0x2en ? 'subprogram' : 'parameter',name);
    }
  } catch (error) {
    if (!error.payload) throw error;
    const {why,part,offset} = error.payload;
    throw Error(`${why} at ${part}+0x${offset.toString(16)}`);
  } finally { reader[Symbol.dispose](); }
} finally {
  for (const {fd} of sections.values()) fs.closeSync(fd);
  fs.rmSync(work,{force:true,recursive:true});
}
