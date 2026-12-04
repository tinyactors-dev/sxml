import {closeSync,openSync,readSync,readFileSync} from "node:fs";
import {parseArgs} from "node:util";
import {execute} from "./portable/host.mjs";

export const program=readFileSync(new URL("./examples/deployments.guest",import.meta.url),"utf8");
const inventory=[
  {service:"billing",release:"r17"}, {service:"search",release:"r18"},
  {service:"billing",release:"r17"}, {service:"queue",release:"r17"}
];
const owners=new Map([["billing","payments"],["search","discovery"],["queue","platform"]]);
function record(v) { return v!==null && typeof v==="object" && !Array.isArray(v); }
function fields(v,keys) { return record(v) && Object.keys(v).length===keys.length && keys.every(k=>Object.hasOwn(v,k)); }
export function catalog(trace=[]) {
  return new Map([
    ["listDeployments", {
      accepts:v=>fields(v,["environment"]) && v.environment==="prod",
      run:()=>{ trace.push("listDeployments"); return inventory; },
      returns:v=>Array.isArray(v) && v.every(r=>fields(r,["service","release"]) &&
              typeof r.service==="string" && typeof r.release==="string")
    }],
    ["getOwners", {
      accepts:v=>fields(v,["services"]) && Array.isArray(v.services) && v.services.length<=16 &&
              v.services.every(s=>typeof s==="string" && owners.has(s)),
      run:({services})=>{ trace.push("getOwners"); return Object.fromEntries(services.map(s=>[s,owners.get(s)])); },
      returns:v=>record(v) && Object.values(v).every(s=>typeof s==="string")
    }]
  ]);
}
if(import.meta.main) {
  const {values,positionals}=parseArgs({options:{program:{type:"string"},input:{type:"string"},
    "initial-memory-mib":{type:"string"},"max-memory-mib":{type:"string"}},
    allowPositionals:true});
  if(positionals.length>1) throw Error("expected at most one release name");
  let source=program;
  if(values.program!==undefined) {
    const fd=values.program==="-" ? 0 : openSync(values.program,"r");
    const buf=Buffer.alloc(8193);
    let used=0;
    try {
      while(used<buf.length) {
        const n=readSync(fd,buf,used,buf.length-used,null);
        if(!n) break;
        used+=n;
      }
    } finally { if(values.program!=="-") closeSync(fd); }
    if(used>8192) throw Error("source exceeds 8192 bytes");
    source=new TextDecoder("utf-8",{fatal:true}).decode(buf.subarray(0,used));
  }
  if(values.input && Buffer.byteLength(values.input)>16384) throw Error("input exceeds 16384 bytes");
  const input=values.input===undefined ? {withdrawnRelease:positionals[0]??"r17"} : JSON.parse(values.input);
  const trace=[];
  const {createRunner}=await import("./build/compiled/app.mjs");
  const module=new WebAssembly.Module(readFileSync(new URL("./build/compiled/app.wasm",import.meta.url)));
  const runner=createRunner({initialMemoryMiB:values["initial-memory-mib"]===undefined ? undefined : Number(values["initial-memory-mib"]),
     maxMemoryMiB:values["max-memory-mib"]===undefined ? undefined : Number(values["max-memory-mib"])},new WebAssembly.Instance(module,{}));
  const result=await execute(runner,source,input,
    {tools:catalog(trace),authorize:({name})=>["listDeployments","getOwners"].includes(name)});
  console.log(JSON.stringify({tools:trace,result},null,2));
  if(result.tag==="failed") process.exitCode=1;
}
