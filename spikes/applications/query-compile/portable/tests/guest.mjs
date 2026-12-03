import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {openSync,closeSync,mkdtempSync,readFileSync,rmSync,writeFileSync} from "node:fs";
import {join,resolve} from "node:path";
import {tmpdir} from "node:os";
import {fileURLToPath,pathToFileURL} from "node:url";
import {catalog,module as original} from "../../../codemode/demo.mjs";
import {start} from "../../machine/host.mjs";
const app=fileURLToPath(new URL("../../../codemode/",import.meta.url));
const build=resolve(process.argv[2]);
const js=await import(pathToFileURL(join(build,"app.mjs")));
const tmp=mkdtempSync(join(tmpdir(),"guest-"));
const sourceBuild=process.argv[3] && resolve(process.argv[3]);
const sourceVM=sourceBuild && await import(pathToFileURL(join(sourceBuild,"app.mjs")));
const sourceMessages=[],sourceResults=[];
let comparisons=0,executions=0;
function encode(v,epoch) {
  let seq=0;
  function item(v) {
    const kind=v===null?"null":Array.isArray(v)?"array":({object:"record",boolean:"bool",number:"int",string:"str"})[typeof v];
    const aggregate=["record","array"].includes(kind);
    const keys=kind==="record"?Object.keys(v):[];
    return {kind,keys,text:aggregate?epoch:(kind==="str"?v:""),
      num:aggregate?++seq:(kind==="int"||kind==="bool"?Number(v):0),
      items:aggregate?Object.values(v).map(item):[]};
  }
  return item(v);
}
function decode(v){
  switch(v.kind){
    case "record":return Object.fromEntries(v.keys.map((k,i)=>[k,decode(v.items[i])]));
    case "array":return v.items.map(decode);
    case "bool":return !!v.num;
    case "int":return v.num;
    case "str":return v.text;
    case "null":return null;
    default:throw Error(v.kind);
  }
}
function fresh(fuel,quota){
  return {pc:1,fuel,quota,ticket:0,phase:"new",reason:"",name:"",value:encode(null,""),stack:[],locals:[],scopes:[],loops:[]};
}
function external(cmd,args,input="") {
  const src=join(tmp,"stdin"),dest=join(tmp,"stdout");
  writeFileSync(src,input);
  const a=openSync(src,"r"),b=openSync(dest,"w");
  try {execFileSync(cmd,args,{stdio:[a,b,"inherit"]});}
  finally {closeSync(a);closeSync(b);}
  return JSON.parse(readFileSync(dest,"utf8"));
}
function assemble(source){
  const file=join(tmp,"input.guest");
  writeFileSync(file,source);
  return external(process.env.SXML||"sxml",["xquery","--method=text",
    "--param=grammar="+join(app,"guest.ixml"),"--param=sheet="+join(app,"lower.xsl"),"--param=source="+file,
    join(app,"portable/evaluator/assemble.xq")]);
}
const messages=[],states=[];
function apply(message){
  const s=js.run(message,524288);
  messages.push(message);states.push(s);comparisons++;
  return s;
}
function fromSource(source,session,signal,ticket,value) {
  const request={source,session,signal,ticket,value};
  const next=sourceVM.run(request,524288);
  sourceMessages.push(request);sourceResults.push(next);
  return next;
}
async function compare(source,input,tools,deny=false){
  executions++;
  const {session,event}=start(original,source,input);
  let ref=event;
  const program=assemble(source);
  assert.ok(program.length);
  let state=apply({program,state:fresh(10000,8),signal:"start",ticket:0,value:encode(input,"input")});
  let live;
  if (sourceVM) {
    live=fromSource(source,{program:[],state:fresh(250000,8)},"start",0,encode(input,"input"));
    assert.deepEqual(live.program,program);
  }
  while(state.phase==="waiting"){
    if(live){assert.equal(live.state.phase,"waiting");assert.equal(live.state.name,state.name);
      assert.deepEqual(decode(live.state.value),decode(state.value));}
    assert.equal(ref.tag,"request");assert.equal(ref.name,state.name);
    assert.deepEqual(decode(state.value),JSON.parse(JSON.stringify(ref.args)));
    const wrong={program,state,signal:"grant",ticket:state.ticket+1,value:encode(null,"")};
    assert.deepEqual(apply(wrong),state);
    const reply=deny?null:await tools.get(state.name).run(decode(state.value));
    if(live) live=fromSource("",live,deny?"deny":"grant",state.ticket,encode(reply,"reply"+state.ticket));
    ref=deny?session.deny(ref):session.resume(ref,reply);
    state=apply({...wrong,signal:deny?"deny":"grant",ticket:state.ticket,value:encode(reply,"reply"+state.ticket)});
  }
  if(live){assert.equal(live.state.phase,state.phase);assert.deepEqual(decode(live.state.value),decode(state.value));}
  assert.equal(state.phase,ref.tag);
  if (ref.tag==="done") assert.deepEqual(decode(state.value),JSON.parse(JSON.stringify(ref.value)));
  else assert.equal(state.reason,ref.code);
}
try {
  for(const name of ["deployments","loops"]){
    const src=readFileSync(join(app,"examples",name+".guest"),"utf8");
    for(const release of ["r17","r18","unknown"])await compare(src,{withdrawnRelease:release},catalog());
  }
  await compare("return await tools.one({});",{},new Map(),true);
  await compare("return input.map(x => await tools.one({v:x}));",["a","b"],new Map([["one",{run:x=>x.v}]]));
  await compare("return input.groups.map(g => g.map(v => ({name:v})));",{groups:[["é","𐐷"],[]]},new Map());
  await compare("let x=1; if(true){let x=2;} return x;",{},new Map());
  await compare("let a=[]; return a === a;",{},new Map());
  await compare("let a=[]; return a === [];",{},new Map());
  await compare('return input.x ?? await tools.missing({});',{x:0},new Map());
  for(const src of ["return unknown;","const x=1; x=2; return x;","return 4294967296;","let x=[];",
    "return size(1);","return {a:1,a:2};","return await tools.x(1);","if(1) return 7; return 0;",
    'return not("x");',"return input.filter(x => x);"])await compare(src,[1],new Map());
  const endless=assemble("while(true) {} return 0;");
  const exhausted=apply({program:endless,state:fresh(50,1),signal:"start",ticket:0,value:encode(null,"")});
  assert.equal(exhausted.reason,"budget");assert.equal(exhausted.fuel,0);
  const via=external(process.execPath,[fileURLToPath(new URL("targets.mjs",import.meta.url)),build],JSON.stringify(messages));
  assert.deepEqual(via,states);
  if(sourceVM){
    for(const [text,fuel,why] of [["return #;",20000,"syntax"],["return 1;",1,"budget"],[" ".repeat(8193),100000,"limit"]]){
      assert.equal(fromSource(text,{program:[],state:fresh(fuel,8)},"start",0,encode(null,"")).state.reason,why);
    }
    assert.deepEqual(external(process.execPath,[fileURLToPath(new URL("targets.mjs",import.meta.url)),sourceBuild],
                              JSON.stringify(sourceMessages)),sourceResults);
    console.log(sourceMessages.length+" source and continuation calls agreed on C, JS and Wasm; guest text parsed inside each artifact");
  }
  console.log(comparisons+" evaluator calls checked on C, standalone JS and Wasm; "+executions+" guest executions compared with the original VM");
} finally {rmSync(tmp,{recursive:true,force:true});}
