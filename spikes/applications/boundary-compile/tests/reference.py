"""Cross-check the current executable XQuery meanings and the generated JS bindings."""
import json
from pathlib import Path
import subprocess as sp
import tempfile

root=Path(__file__).resolve().parents[1]
cases = {
    "argv":[{"words":w} for w in ([],["-v","--jobs=04","","--","--draft"],["--jobs","65"],["--jobs="],["--jobs"],["é","-x"])],
    "links":[{"keys":keys,"source":"/p","links":[{"ordinal":1,"href":"x","target":"/x"}]} for keys in ([],["/x"],["/x","/x"])],
    "h2":[{"input":x} for x in ([],[0,0],[0,0,8,6,0,128,0,0,3],[255,255,255,9,255,255,255,255,255])],
}
runner="""globalThis.WebAssembly=undefined;
import {readFileSync} from "node:fs";
const [name, path] = process.argv.slice(1);
const inputs=JSON.parse(readFileSync(path));
const world=name==='h2'?'htwo':name;
const {api}=await (await import('./build/'+name+'/js/'+world+'.js')).instantiate({});
console.log(JSON.stringify(inputs.map(d=>{
  if(name==='h2')return api.readHeader(Uint8Array.from(d.input));
  if(name==='links'){const c=new api.Checker(d.keys);try{return c.checkPage(d.source,d.links);}finally{c[Symbol.dispose]();}}
  try {const x=api.parse(d.words);return {tag:'ok',val:{...x,files:Array.from(x.files)}};}
  catch(e){return {tag:'err',val:e.payload};}
})));"""
with tempfile.TemporaryDirectory() as work:
    path=Path(work)/'case.json'
    for name,inputs in cases.items():
        expected=[]
        for d in inputs:
            path.write_text(json.dumps(d))
            expected.append(json.loads(sp.check_output([root/'reference',root/name,path])))
        path.write_text(json.dumps(inputs))
        actual=json.loads(sp.check_output(['node','--input-type=module','-e',runner,name,str(path)],cwd=root))
        assert actual==expected,(name,actual,expected)
print("All three XQuery specifications agreed with the bound API.")
