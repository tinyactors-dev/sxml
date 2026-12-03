import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {openSync,closeSync,readFileSync,writeFileSync,mkdtempSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {resolve,join} from "node:path";
import {fileURLToPath,pathToFileURL} from "node:url";
import {H2Error} from "../../../h2-parser/parser.mjs";
import {suite} from "../../../h2-parser/test.mjs";
const build=resolve(process.argv[2]), {run,contract}=await import(pathToFileURL(join(build,"app.mjs")));
function zero(t){
  if(t==="string")return "";
  if(t==="u32")return 0;
  if(t==="bool")return false;
  if(t.startsWith("array:"))return [];
  return Object.fromEntries(Object.entries(contract.records[t]).map(([k,kind])=>[k,zero(kind)]));
}
const labels=["DATA","HEADERS","PRIORITY","RST_STREAM","SETTINGS","PUSH_PROMISE","PING","GOAWAY","WINDOW_UPDATE","CONTINUATION","STREAM_ERROR"];
const codes={1:"PROTOCOL_ERROR",3:"FLOW_CONTROL_ERROR",6:"FRAME_SIZE_ERROR",9:"COMPRESSION_ERROR",256:"TRUNCATED",512:"closed",513:"LOCAL_LIMIT"};
function project(v) {
  const e={type:labels[v.kind],stream:v.stream};
  const octets=Uint8Array.from(v.bytes);
  const fields=v.fields.map(f=>({...f,name:Uint8Array.from(f.name),value:Uint8Array.from(f.value)}));
  const priority={exclusive:v.exclusive,dependency:v.dependency,weight:v.weight};
  switch(v.kind){
    case 0:return {...e,data:octets,endStream:!!(v.flags&1),flowBytes:v.flow};
    case 1:return {...e,fields,endStream:!!(v.flags&1),...(v.hasPriority?{priority}:{})};
    case 2:return {...e,...priority};
    case 3:return {...e,errorCode:v.error};
    case 4:return {...e,settings:v.settings,ack:!!(v.flags&1)};
    case 5:return {...e,promisedStream:v.promised,fields};
    case 6:return {...e,opaque:octets,ack:!!(v.flags&1)};
    case 7:return {...e,debug:octets,lastStream:v.last,errorCode:v.error};
    case 8:return {...e,increment:v.increment};
    case 10:return {...e,code:codes[v.error]};
    default:throw Error("unexpected event");
  }
}
const samples=new Map();
class Adapter {
  constructor({peer,onEvent,maxBlockBytes,maxListBytes}){
    this.s=zero("Protocol");this.emit=onEvent;this.step(peer);
    if(maxBlockBytes!==undefined)this.step("max-block",[],maxBlockBytes);
    if(maxListBytes!==undefined)this.step("max-list",[],maxListBytes);
  }
  step(command,bytes=[],limit=0){
    const req={session:this.s,command,bytes:[...bytes],limit};
    const s=run(req,Number(process.argv[3] ?? 131072));this.s=s;
    const key=[command,s.status,s.events.map(e=>e.kind).join(","),s.decoder.table.length,s.decoder.must].join("/");
    if(!samples.has(key))samples.set(key,[req,s]);
    for(const event of s.events)this.emit(project(event));
    if(s.status)throw new H2Error(codes[s.status],s.offset,codes[s.status]);
  }
  feed(bytes){this.step("feed",bytes);}
  finish(){this.step("finish");}
  setReceiveLimits({tableSize,frameSize,enablePush}){
    if(tableSize!==undefined)this.step("table",[],tableSize);
    if(frameSize!==undefined)this.step("limit",[],frameSize);
    if(enablePush!==undefined)this.step("push",[],+enablePush);
  }
}
suite(Adapter);
const dir=mkdtempSync(join(tmpdir(),"protocol-"));
try {
  const all=[...samples.values()];
  writeFileSync(join(dir,"in"),JSON.stringify(all.map(x=>x[0])));
  const a=openSync(join(dir,"in"),"r"),b=openSync(join(dir,"out"),"w");
  try {execFileSync(process.execPath,[fileURLToPath(new URL("targets.mjs",import.meta.url)),build],{stdio:[a,b,"inherit"]});}
  finally {closeSync(a);closeSync(b);}
  assert.deepEqual(JSON.parse(readFileSync(join(dir,"out"))),all.map(x=>x[1]));
  console.log(all.length+" distinct protocol transitions agreed across native C, JS and Wasm");
} finally {rmSync(dir,{recursive:true,force:true});}
