import assert from 'node:assert/strict';
import {pathToFileURL} from "node:url";
import {resolve} from "node:path";
const keys=Array.from({length:653},(_,i)=>'/page/'+i);
const links=Array.from({length:450},(_,i)=>({at:i+1,href:'/link/'+i,target:i%15===0?'/missing/'+i:keys[(i*71)%keys.length]}));
const request={keys,source:'/home',links};
const results=[];
const dirs=process.argv.slice(2);if(dirs.length!==2)throw Error('supply the unboxed and checked build directories');
for (const mode of ['auto','checked']){
  const lib=await import(pathToFileURL(resolve(dirs[results.length],'app.mjs')));
  const p=new Uint32Array(2**21); lib.initWords(p);
  const c=lib.codec(lib.contract,p), input=c.put(lib.contract.input,request), first=p[0];
  const run=()=>{p[0]=first;return lib.runWords(p,input)};
  results.push(c.get(lib.contract.output,run()));
  for(let i=0;i<5;i++)run();
  const ms=[];
  for(let i=0;i<9;i++){const start=performance.now();run();ms.push(performance.now()-start)}
  console.log(mode,ms.sort((a,b)=>a-b)[4].toFixed(2)+' ms',4*(p[0]-first)+' evaluation bytes');
}
assert.deepEqual(results[0],results[1]);assert.equal(results[0].length,30);
