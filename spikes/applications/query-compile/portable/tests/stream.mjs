import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {H2Parser} from "../../../h2-parser/parser.mjs";
const {run}=await import(pathToFileURL(resolve(process.argv[2],"app.mjs")));
const {api}=await (await import("../../../boundary-compile/build/h2/js/htwo.js")).instantiate({});
const corpus=JSON.parse(readFileSync(new URL("../../../h2-parser/oracle.json",import.meta.url)));
const status={ok:0,"protocol-error":1,"frame-size-error":6,truncated:256,"stream-frame-size-error":262,"bad-call":512};
const seeds={phase:"",preface:0,first:false,pending:0,total:0,start:0,maximum:0,length:0,partial:[],frame:{offset:0,kind:0,flags:0,stream:0,payload:[],status:0},frames:[],status:0,offset:0};
function parser(peer) {
  let s=seeds;
  function call(command,bytes=[],limit=0){return s=run({command,bytes:[...bytes],limit,state:s},Number(process.argv[3] ?? 16384));}
  call(peer);return call;
}
let splits=0;
function compare(peer,bytes,split,codec){
  const legacy=new api.Parser(peer), step=parser(peer);
  try {
    for(const chunk of [bytes.subarray(0,split),bytes.subarray(split)]) {
      const expected=legacy.feed(chunk), got=step("feed",chunk);
      assert.equal(got.status,status[expected.status]);assert.equal(got.offset,Number(expected.offset));
      assert.deepEqual(got.frames,expected.frames.map(f=>({...f,offset:Number(f.offset),payload:[...f.payload],status:status[f.status]})));
      for(const f of got.frames) if(codec){
        codec.start=f.offset;codec.streamSizeError=f.status===262;
        codec.complete({type:f.kind,flags:f.flags,stream:f.stream,length:f.payload.length},Uint8Array.from(f.payload));
      }
      if(got.status)break;
    }
    assert.equal(step("finish").status,status[legacy.finish()]);
  } finally {legacy[Symbol.dispose]();}
}
for(const [key,peer] of [["client","client"],["server","server"],["frames","server"]]){
  const bytes=Buffer.from(corpus[key],"hex");
  for(let i=0;i<=bytes.length;i++){compare(peer,bytes,i);splits++;}
  const wanted=[],actual=[],old=new H2Parser({peer,onEvent:e=>wanted.push(e)});
  old.feed(bytes);old.finish();
  compare(peer,bytes,Math.floor(bytes.length/2),new H2Parser({peer,onEvent:e=>actual.push(e)}));
  assert.deepEqual(actual,wanted);
}
const open=Buffer.from("000000040000000000","hex");
for(const header of ["000000060000000000","000001020000000001ff","000000090400000001","000000010000000001","000000ff0000000000","000000040100000000"]){
  const bytes=Buffer.concat([open,Buffer.from(header,"hex")]);
  for(let i=0;i<=bytes.length;i++){compare("server",bytes,i);splits++;}
}
console.log(splits+" streaming splits matched the WIT reader; all three HPACK event traces matched through the existing codec");
