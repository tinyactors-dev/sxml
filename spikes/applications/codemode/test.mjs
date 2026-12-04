import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {test} from "node:test";
import {catalog,program} from "./demo.mjs";
import {execute,start,loadMachine} from "../query-compile/machine/host.mjs";

const module=loadMachine(readFileSync(new URL("./build/machine.wasm",import.meta.url)));
const plain=v=>JSON.parse(JSON.stringify(v));
const value=(source,input={},limits={})=>{
  const {event}=start(module,source,input,limits);
  assert.equal(event.tag,"done",JSON.stringify(event));
  return plain(event.value);
};
const run=(release,tools,authorize)=>execute(module,program,{withdrawnRelease:release},{tools,authorize});
const allow=()=>true;

test("core module has no imports, a two MiB minimum and an eight MiB hard ceiling",()=>{
  assert.deepEqual(WebAssembly.Module.imports(module),[]);
  const a=new WebAssembly.Instance(module,{}), b=new WebAssembly.Instance(module,{});
  assert.equal(a.exports.memory.buffer.byteLength,2*1024*1024);
  assert.equal(a.exports.memory.grow(96),32);
  assert.throws(()=>a.exports.memory.grow(1),RangeError);
  assert.equal(b.exports.memory.buffer.byteLength,2*1024*1024);
  assert.notEqual(a.exports.memory,b.exports.memory);
  assert.equal(loadMachine(module),module);
});

test("original deployment program, filtered views and deduplicated request",async()=>{
  const trace=[], args=[];
  const event=await run("r17",catalog(trace),e=>{args.push(plain(e.args)); return true;});
  assert.equal(event.tag,"done");
  assert.deepEqual(plain(event.value),[{service:"billing",owner:"payments"},{service:"queue",owner:"platform"}]);
  assert.deepEqual(trace,["listDeployments","getOwners"]);
  assert.deepEqual(args,[{environment:"prod"},{services:["billing","queue"]}]);
});
test("no affected deployments skips the owners request",async()=>{
  const trace=[];
  const event=await run("fixed",catalog(trace),allow);
  assert.deepEqual(plain(event.value),[]);
  assert.deepEqual(trace,["listDeployments"]);
});
test("scope-aware authorization before each dispatch, including default denial",async()=>{
  const trace=[];
  assert.equal((await run("r17",catalog(trace))).code,"denied");
  assert.deepEqual(trace,[]);
  assert.equal((await run("r17",catalog(trace),e=>e.name==="listDeployments")).code,"denied");
  assert.deepEqual(trace,["listDeployments"]);
  const bad='return await tools.listDeployments({environment:"other"});';
  assert.equal((await execute(module,bad,{},{tools:catalog(trace),authorize:allow})).code,"denied");
  assert.deepEqual(trace,["listDeployments"]);
});
test("unknown tool, invalid reply and policy error terminate closed",async()=>{
  const q='return await tools.lookup({});';
  const empty=new Map();
  assert.equal((await execute(module,q,{},{tools:empty,authorize:allow})).code,"denied");
  let calls=0;
  const tools=new Map([["lookup",{accepts:()=>true,returns:()=>false,run:()=>++calls}]]);
  assert.equal((await execute(module,q,{},{tools,authorize:()=>{throw Error();}})).code,"denied");
  assert.equal(calls,0);
  assert.equal((await execute(module,q,{},{tools,authorize:allow})).code,"denied");
  assert.equal(calls,1);
});
test("independent sessions, pending IDs, single use and terminal transitions",()=>{
  const src='let first=await tools.one({}); return await tools.two({first:first});';
  const a=start(module,src,{}), b=start(module,src,{});
  assert.throws(()=>a.session.resume(b.event,0),/foreign/);
  const two=a.session.resume(a.event,"independent");
  assert.equal(two.id,2);
  assert.equal(two.args.first,"independent");
  assert.throws(()=>a.session.resume(a.event,0),/stale/);
  assert.equal(a.session.resume(two,21).value,21);
  assert.throws(()=>a.session.resume(two,0),/stale/);
  assert.equal(b.session.deny(b.event).code,"denied");
  assert.throws(()=>b.session.resume(b.event,0),/stale/);
});
test("fuel meters parsing, loops and collection work across suspension",()=>{
  assert.equal(start(module,'return 1;',{},{fuel:1}).event.code,"budget");
  const a=start(module,'let r=await tools.one({}); while(true) {} return r;',{},{fuel:4000});
  assert.equal(a.event.tag,"request");
  const e=a.session.resume(a.event,1);
  assert.equal(e.code,"budget"); assert.equal(e.remaining,0);
  const src='let a=await tools.one({}); return [...new Set(a)];';
  const b=start(module,src,{}, {fuel:4500});
  assert.equal(b.session.resume(b.event,Array.from({length:200},(_,i)=>i)).code,"budget");
  const c=start(module,'let a=await tools.one({}); return await tools.two({v:a});',{}, {requests:1});
  assert.equal(c.session.resume(c.event,true).code,"request-limit");
  const d=start(module,'let a=await tools.one({}); return a;',{}, {requests:0});
  assert.equal(d.event.code,"request-limit");
  const fast=start(module,src,{}, {fuel:10000});
  const done=fast.session.resume(fast.event,[1,1]);
  assert.ok(done.remaining < fast.event.remaining && fast.event.remaining < 10000);
});
test("runtime errors and quotas are typed and terminal",()=>{
  const cases=[
    ["return 1", "syntax"],["return unknown;","binding"],
    ["const x=1; x=2; return x;","binding"],["return 4294967296;","type"],
    ["let x=[];","missing-return"],["return size(1);","type"],
    ["return {a:1,a:2};","type"],["return await tools.x(1);","type"],
    ["return Math.random();","syntax"],[" ".repeat(8193),"limit"]
  ];
  for(const [src,code] of cases) assert.equal(start(module,src,{}).event.code,code,src);
  const a=start(module,'return await tools.data({});',{});
  assert.equal(a.session.resume(a.event,"x".repeat(20000)).code,"reply-format-or-size");
  assert.equal(start(module,'return input;',Array(20000).fill(1)).event.code,"input-format-or-size");
  assert.equal(start(module,'return input;',Array(800).fill("é".repeat(20))).event.code,"input-format-or-size");
  const output='let row=input; return [row,row,row];';
  assert.equal(start(module,output,"A".repeat(7500)).event.code,"limit");
});
test("new programs use the same binary; nested loops, lexical scope and lazy fallback",()=>{
  assert.deepEqual(value('return input.groups.map(g => g.map(v => ({name:v})));',
    {groups:[["é","𐐷"],[]]}),[[{name:"é"},{name:"𐐷"}],[]]);
  assert.deepEqual(value('let x=1; if(true){let x=2;} return x;'),1);
  assert.deepEqual(value('return input.x ?? await tools.missing({});',{x:0}),0);
  assert.equal(value('return input.x ?? "unassigned";',{}),"unassigned");
  assert.deepEqual(value('let out=[]; for(let row of input){out=append(out,row);} return out;',[null,false,2]),
    [null,false,2]);
  assert.equal(value('return input["__proto__"];',JSON.parse('{"__proto__":"ordinary data"}')),"ordinary data");
});
test("the alternate loop program agrees with the pipeline on both paths",async()=>{
  const loops=readFileSync(new URL("./examples/loops.guest",import.meta.url),"utf8");
  for(const r of ["r17","r18","unknown"]) {
    const input={withdrawnRelease:r}, trace=[], expectedTrace=[];
    const expected=await execute(module,program,input,{tools:catalog(expectedTrace),authorize:allow});
    const actual=await execute(module,loops,input,{tools:catalog(trace),authorize:allow});
    assert.deepEqual(plain(actual.value),plain(expected.value)); assert.deepEqual(trace,expectedTrace);
  }
});
test("independent JS expectations for generated data and unseen expressions",()=>{
  const pick='return input.rows.filter(x => x.release === input.target).map(x => x.id);';
  for(let seed=0;seed<32;seed++) {
    const rows=Array.from({length:seed},(_,i)=>({id:i,release:(i*17+seed)%5}));
    const target=seed%5;
    assert.deepEqual(value(pick,{rows,target}),rows.filter(x=>x.release===target).map(x=>x.id));
  }
  for(let i=0;i<20;i++) assert.equal(value(`return [${i},${i+1}][1];`),i+1);
});
test("repeated suspensions share fuel, independent of the call-count limit",()=>{
  const s='while(true){let a=await tools.one({});} return 0;';
  const probe=start(module,s,{}, {fuel:10000});
  const firstCost=10000-probe.event.remaining;
  let {session,event}=start(module,s,{}, {fuel:firstCost+30,requests:64});
  let calls=0;
  while(event.tag==="request"){ calls++; event=session.resume(event,null); }
  assert.ok(calls>1 && calls<64);
  assert.equal(event.code,"budget");
});
test("immutable arrays eventually meet their arena quota at ample fuel",()=>{
  const e=start(module,'let a=[]; while(true){a=append(a,1);} return a;',{}, {fuel:2000000}).event;
  assert.equal(e.code,"limit"); assert.ok(e.remaining>0);
});
test("raw ABI validates ticket, terminal status, input framing and Unicode",()=>{
  const enc=new TextEncoder(), source=enc.encode('return await tools.x({});');
  const fresh=()=>new WebAssembly.Instance(module,{}).exports;
  let e=fresh(), port=new Uint8Array(e.memory.buffer,e.port(),16384);
  port.set(source); port[source.length]=0;
  assert.equal(e.start(source.length,1,10000,1),2);
  assert.equal(e.resume(e.ticket()+1,1),-1);
  port[0]=0;
  assert.equal(e.resume(e.ticket(),1),3);
  assert.equal(e.resume(e.ticket(),1),-1);
  assert.equal(e.start(source.length,1,10000,1),-1);
  for(const payload of [[4,1,0,0,0,255],[3,0],[0,9],[5,255,255,255,127]]) {
    e=fresh(); port=new Uint8Array(e.memory.buffer,e.port(),16384);
    port.set(source); port.set(payload,source.length);
    assert.throws(()=>e.start(source.length,payload.length,10000,0),WebAssembly.RuntimeError);
    assert.equal(e.error(),7);
  }
});
test("an effect inside collection evaluation retains locals, accumulator and iterator",()=>{
  const src='return input.map(x => await tools.label({id:x}));';
  const a=start(module,src,["one","two"]);
  assert.deepEqual(plain(a.event.args),{id:"one"});
  const b=a.session.resume(a.event,"first");
  assert.deepEqual(plain(b.args),{id:"two"});
  assert.deepEqual(plain(a.session.resume(b,"second").value),["first","second"]);
});

test("sessions grow independently on demand across two tool boundaries",()=>{
  const mib=1024*1024;
  const src=`const rows=await tools.rows({});
    const mapped=rows.map(x => x);
    const ack=await tools.ack({count:mapped.length});
    return {ack:ack,count:mapped.length,first:mapped[0]};`;
  const begin=maxMemoryMiB=>start(module,src,{}, {maxMemoryMiB,fuel:2000000});
  const small=begin(2), medium=begin(4), large=begin(8);
  const rows=Array(1500).fill("a");
  for (const run of [large,small,medium]) {
    assert.equal(run.event.name,"rows");
    assert.equal(run.session.memoryBytes,2*mib);
  }
  const ack=large.session.resume(large.event,rows);
  assert.equal(ack.name,"ack");
  assert.equal(ack.args.count,rows.length);
  assert.ok(large.session.memoryBytes>4*mib && large.session.memoryBytes<=8*mib);
  for (const [run,max] of [[small,2],[medium,4]]) {
    assert.equal(run.session.memoryBytes,2*mib);
    const err=run.session.resume(run.event,rows);
    assert.equal(err.code,"limit");
    assert.ok(err.remaining>0 && run.session.memoryBytes<=max*mib);
  }
  assert.deepEqual(plain(large.session.resume(ack,"ok").value),{ack:"ok",count:1500,first:"a"});
});

test("initial and maximum sizes validate at the host and raw boundaries",()=>{
  const mib=1024*1024;
  for (const initialMemoryMiB of [2,2.0625,5,8]) {
    const run=start(module,'return 7;',{}, {initialMemoryMiB});
    assert.equal(run.event.value,7);
    assert.equal(run.session.memoryBytes,initialMemoryMiB*mib);
  }
  for(const [initialMemoryMiB,maxMemoryMiB] of [[1,8],[3,2],[2,9],[2.01,8],[2,NaN],[2,"8"]]) {
    assert.equal(start(module,'return 7;',{}, {initialMemoryMiB,maxMemoryMiB}).event.code,"limit");
  }
  const e=new WebAssembly.Instance(module,{}).exports;
  for(const args of [[31,128],[32,129],[48,32],[-1,-1]]) assert.equal(e.configure_memory(...args),-1);
  assert.equal(e.configure_memory(48,64),0);
  assert.equal(e.memory.buffer.byteLength,3*mib);
  const text=new TextEncoder().encode('return await tools.x({});');
  const wire=new Uint8Array(e.memory.buffer,e.port(),text.length+1);
  wire.set(text); wire[text.length]=0;
  assert.equal(e.start(text.length,1,10000,1),2);
  assert.equal(e.configure_memory(64,128),-1);
  wire[0]=0;
  assert.equal(e.resume(e.ticket(),1),3);
});
