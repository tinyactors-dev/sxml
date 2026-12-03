// One bounded, typed message per boundary crossing. This host needs only the
// standard WebAssembly and text APIs. Programs never pass through eval or Function.
const PORT = 16384, SOURCE = 8192;
const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", {fatal:true, ignoreBOM:true});
const errors = ["ok","syntax","budget","limit","lowering","binding","type",
                "wire","denied","request-limit","missing-return"];

function pack(value, capacity) {
  const dst = new Uint8Array(capacity), view = new DataView(dst.buffer);
  let p = 0;
  function space(n) { if (n > capacity-p) throw new RangeError("message size limit"); }
  function byte(n) { space(1); dst[p++] = n; }
  function u32(n) { space(4); view.setUint32(p,n,true); p+=4; }
  function put(v,depth) {
    if (depth>48) throw new RangeError("message depth limit");
    if (v===null) { byte(0); return; }
    if (typeof v==="boolean") { byte(v?2:1); return; }
    if (Number.isInteger(v) && v>=0 && v<=0xffffffff) { byte(3); u32(v); return; }
    if (typeof v==="string") {
      byte(4);
      if (v.length>capacity-p) throw new RangeError("string size limit");
      const at=p; u32(0);
      if (!v.isWellFormed()) throw new TypeError("expected Unicode scalar string");
      const {read,written}=encoder.encodeInto(v,dst.subarray(p));
      if (read!==v.length) throw new RangeError("string size limit");
      view.setUint32(at,written,true); p+=written; return;
    }
    if (Array.isArray(v)) {
      byte(5); u32(v.length); space(v.length);
      for (let i=0;i<v.length;i++) put(v[i],depth+1);
      return;
    }
    if (v && typeof v==="object" && [null,Object.prototype].includes(Object.getPrototypeOf(v))) {
      byte(6); const at=p; u32(0); let count=0;
      for (const k in v) {
        if (!Object.hasOwn(v,k)) continue;
        put(k,depth+1); put(v[k],depth+1); count++;
      }
      view.setUint32(at,count,true); return;
    }
    throw new TypeError("expected null, bool, u32, text, list or record");
  }
  put(value,0);
  return dst.subarray(0,p);
}

function unpack(src) {
  const view=new DataView(src.buffer,src.byteOffset,src.byteLength);
  let p=0;
  function u32() { const n=view.getUint32(p,true); p+=4; return n; }
  function read(depth) {
    if (depth>48 || p>=src.length) throw new Error("invalid output");
    const kind=src[p++];
    if (kind<=2) return [null,false,true][kind];
    if (kind===3) return u32();
    const n=u32();
    if (n>src.length-p) throw new Error("invalid length");
    if (kind===4) { const result=decoder.decode(src.subarray(p,p+n)); p+=n; return result; }
    if (kind===5) return Object.freeze(Array.from({length:n},()=>read(depth+1)));
    if (kind!==6) throw new Error("invalid tag");
    const result=Object.create(null);
    for(let i=0;i<n;i++) {
      const key=read(depth+1);
      if(typeof key!=="string" || Object.hasOwn(result,key)) throw new Error("invalid key");
      result[key]=read(depth+1);
    }
    return Object.freeze(result);
  }
  const value=read(0);
  if(p!==src.length) throw new Error("invalid trailing bytes");
  return value;
}

export function loadMachine(wasm) {
  const module=wasm instanceof WebAssembly.Module ? wasm : new WebAssembly.Module(wasm);
  if(WebAssembly.Module.imports(module).length) throw new Error("machine must have zero imports");
  return module;
}

// A continuation is an object-identity capability local to this instance.
// Resuming twice, or using a continuation from another session, leaves the
// currently pending request untouched.
export function start(module, source, input, {
  fuel=250000, requests=8, initialMemoryMiB=2, maxMemoryMiB=initialMemoryMiB
}={}) {
  const e=new WebAssembly.Instance(loadMachine(module),{}).exports;
  // memory.grow detaches previous JS views, including across a resume.
  function port() { return new Uint8Array(e.memory.buffer,e.port(),PORT); }
  let pending=null;
  function failed(code) { return Object.freeze({tag:"failed",code,offset:e.location(),remaining:e.remaining()}); }
  function invoke(fn) {
    let status;
    try { status=fn(); }
    catch (ex) {
      if (!(ex instanceof WebAssembly.RuntimeError)) throw ex;
      return failed(errors[e.error()] || "trap");
    }
    if (status===-1) return failed("transition-rejected");
    if (status===3) return Object.freeze({tag:"done",value:unpack(port().subarray(0,e.out_size())),remaining:e.remaining()});
    if (status!==2) throw new Error("invalid machine transition");
    const args=unpack(port().subarray(0,e.out_size()));
    pending=Object.freeze({tag:"request",id:e.ticket(),
      name:decoder.decode(new Uint8Array(e.memory.buffer,e.tool_at(),e.tool_len())),args,remaining:e.remaining()});
    return pending;
  }
  function consume(t) {
    if(!pending || pending!==t) throw new Error("stale or foreign request");
    pending=null;
  }
  const session={
    get memoryBytes() { return e.memory.buffer.byteLength; },
    resume(t,v) {
      consume(t);
      let wire;
      try { wire=pack(v,PORT); } catch { return failed("reply-format-or-size"); }
      port().set(wire);
      return invoke(()=>e.resume(t.id,wire.length));
    },
    deny(t) { consume(t); return invoke(()=>e.deny(t.id)); }
  };
  if(typeof source!=="string" || source.length>SOURCE ||
     !Number.isInteger(fuel) || fuel<1 || fuel>2000000 ||
     !Number.isInteger(requests) || requests<0 || requests>64)
    return {session,event:failed("limit")};
  const validMemory=mib=>Number.isFinite(mib) && mib>=2 && mib<=8 && Number.isInteger(mib*16);
  if(!validMemory(initialMemoryMiB) || !validMemory(maxMemoryMiB) || initialMemoryMiB>maxMemoryMiB)
    return {session,event:failed("limit")};
  // Legacy modules expose only their fixed two MiB configuration.
  const configured=e.configure_memory
    ? e.configure_memory(initialMemoryMiB*16,maxMemoryMiB*16)===0
    : initialMemoryMiB===2 && maxMemoryMiB===2;
  if(!configured) return {session,event:failed("limit")};
  const sourceBytes=encoder.encode(source);
  if(sourceBytes.length>SOURCE) return {session,event:failed("limit")};
  let wire;
  try { wire=pack(input,PORT-sourceBytes.length); } catch { return {session,event:failed("input-format-or-size")}; }
  port().set(sourceBytes); port().set(wire,sourceBytes.length);
  return {session,event:invoke(()=>e.start(sourceBytes.length,wire.length,fuel,requests))};
}

// The trusted embedder registers handlers and supplies per-request authorization.
// Validators run before dispatch and before any response is released to the guest.
export async function execute(module,source,input,{tools=new Map(),authorize=()=>false,...limits}={}) {
  const started=start(module,source,input,limits);
  let event=started.event;
  while(event.tag==="request") {
    const tool=tools.get(event.name);
    let allowed=false;
    try { allowed=!!tool && tool.accepts(event.args)===true && await authorize(event)===true; }
    catch { /* Treat invalid arguments and policy errors as denial. */ }
    if(!allowed) return started.session.deny(event);
    try {
      const reply=await tool.run(event.args);
      if(tool.returns(reply)!==true) return started.session.deny(event);
      event=started.session.resume(event,reply);
    } catch { return Object.freeze({tag:"failed",code:"host-tool",offset:null,remaining:event.remaining}); }
  }
  return event;
}
