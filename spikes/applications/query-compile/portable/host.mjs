// The boundary packs record fields at compile-time offsets. Text uses Unicode
// scalar values. The same arena and result decoder serve JS, C and core Wasm.
export function codec(contract, words, mapHandles) {
  const records = contract.records;
  let floats;
  function floatView(){return floats??=new DataView(new ArrayBuffer(8));}
  function reserve(n) {
    const p=words[0];
    if(n>words.length-p) throw Object.assign(RangeError("input exceeds arena"),{code:2});
    words[0]=p+n;
    return p;
  }
  function put(t,v) {
    if(t==="u32"){
      if(!Number.isInteger(v)||v<0||v>0xffffffff) throw TypeError("expected u32");
      return v;
    }
    if(t==="f32" || t==="f64"){
      if(typeof v!=="number") throw TypeError("expected "+t);
      const view=floatView();
      if(t==="f32"){view.setFloat32(0,v,true);return view.getUint32(0,true);}
      const p=reserve(2);view.setFloat64(0,v,true);
      words[p]=view.getUint32(0,true);words[p+1]=view.getUint32(4,true);return p;
    }
    if(t==="bool"){if(typeof v!=="boolean") throw TypeError("expected boolean"); return +v;}
    if(t==="string"){
      if(typeof v!=="string" || !v.isWellFormed()) throw TypeError("expected Unicode string");
      const chars=Array.from(v),p=reserve(1+chars.length);
      words[p]=chars.length; chars.forEach((s,i)=>words[p+1+i]=s.codePointAt(0)); return p;
    }
    if(t.startsWith("map:")){
      const map = v instanceof Map;
      if(!map && (!v || typeof v!=="object" ||
         ![Object.prototype,null].includes(Object.getPrototypeOf(v))))throw TypeError("expected string-keyed map");
      const entries=map?v.entries():Object.entries(v);
      const n=map?v.size:entries.length, p=reserve(1+n);
      words[p]=n;
      let i=0;
      for(const [key,item] of entries){
        const pair=reserve(2);
        words[p+1+i++]=pair;
        words[pair]=put("string",key);
        words[pair+1]=put(t.slice(4),item);
      }
      return mapHandles ? mapHandles.create(words,p) : p;
    }
    if(t.startsWith("array:")||t.startsWith("seq:")){
      if(!Array.isArray(v)) throw TypeError("expected array");
      const p=reserve(1+v.length); words[p]=v.length;
      v.forEach((x,i)=>words[p+1+i]=put(t.slice(t.indexOf(":")+1),x));return p;
    }
    const fields=Object.entries(records[t]),p=reserve(fields.length);
    if(!v || typeof v!=="object" || Object.keys(v).length!==fields.length) throw TypeError("wrong record shape "+t);
    fields.forEach(([k,kind],i)=>{if(!Object.hasOwn(v,k)) throw TypeError("missing "+k);words[p+i]=put(kind,v[k]);});
    return p;
  }
  function get(t,v){
    if(t==="u32") return v;
    if(t==="f32" || t==="f64"){
      const view=floatView();
      if(t==="f32"){view.setUint32(0,v,true);return view.getFloat32(0,true);}
      view.setUint32(0,words[v],true);view.setUint32(4,words[v+1],true);return view.getFloat64(0,true);
    }
    if(t==="bool") return !!v;
    if(t==="string") return Array.from(words.subarray(v+1,v+1+words[v]),c=>String.fromCodePoint(c)).join("");
    if(t.startsWith("map:")){
      if(mapHandles)v=mapHandles.entries(words,v);
      const object=contract.maps?.javascript==="object";
      const result=object?Object.create(null):new Map();
      for(let i=0;i<words[v];i++){
        const pair=words[v+1+i],key=get("string",words[pair]),item=get(t.slice(4),words[pair+1]);
        if(object)result[key]=item;
        else result.set(key,item);
      }
      return result;
    }
    if(t.startsWith("array:")||t.startsWith("seq:"))
      return Array.from(words.subarray(v+1,v+1+words[v]),x=>get(t.slice(t.indexOf(":")+1),x));
    return Object.fromEntries(Object.entries(records[t]).map(([k,kind],i)=>[k,get(kind,words[v+i])]));
  }
  return {put,get};
}

// A pure evaluation can retry from the original argument when a larger arena
// is needed. Effects are returned as data only after evaluation has finished.
export function createRunner(options={},instance) {
  const limits=contract.memory;
  if (!limits) throw Error("this interface has no configured memory range");
  const initial=(options.initialMemoryMiB??(limits.initialPages/16))*16;
  const maximum=(options.maxMemoryMiB??(initial/16))*16;
  if(!Number.isInteger(initial)||!Number.isInteger(maximum)||initial<limits.initialPages||
     maximum>limits.maximumPages||initial>maximum) throw RangeError("invalid memory range");
  const e=instance?.exports;
  const mapImports=e && contract.maps?.native==="host" ? contract.maps.imports : [];
  const mapHandles=mapImports?.length ? options.maps : undefined;
  // The runner creates handles on input and resolves them on output.
  if(mapImports?.includes("app_map_entries") && typeof mapHandles?.create!=="function")
    throw TypeError("host map input requires maps.create");
  if(mapImports?.includes("app_map_create") && typeof mapHandles?.entries!=="function")
    throw TypeError("host map output requires maps.entries");
  const base=e ? e.__heap_base.value : 0;
  let pages=e ? e.memory.buffer.byteLength/65536 : initial;
  if(pages>maximum)throw RangeError("instance exceeds configured cap");
  let words;
  function size(next){
    if(e && pages<next)e.memory.grow(next-pages);
    pages=next;
    words=e ? new Uint32Array(e.memory.buffer,base,(pages*65536-base)/4) : new Uint32Array(pages*16384);
  }
  size(Math.max(initial,pages));
  return {
    get memoryBytes(){return pages*65536;},
    run(input){
      const instant=contract.clock ? sampleClock(options.now) : null;
      for(;;){
        try {
          if(e) {if(!e.app_init(base,words.length)) throw Object.assign(RangeError("arena too small"),{code:2});}
          else initWords(words);
          const data=codec(contract,words,mapHandles), argument=data.put(contract.input,input);
          let result;
          if(e) result=instant ? e.app_run_at(base,words.length,argument,instant[0],instant[1]) : e.app_run(base,words.length,argument);
          else result=runWords(words,argument,options.maps?.store,instant);
          if(words[1])throw Object.assign(Error("portable query error "+words[1]),{code:words[1]});
          return data.get(contract.output,result);
        } catch(error) {
          if(error.code!==2 || pages===maximum)throw error;
          size(Math.min(maximum,2*pages));
        }
      }
    }
  };
}
