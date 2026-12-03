"""Rebuild the two applications and run identical XQuery-derived fixtures on three targets."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess as sp
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / "tests"


def run(*args, **kw):
    return sp.check_output(list(map(str,args)), text=True, **kw).strip()


def frozen_toolkit(tmp):
    frozen = tmp / "frozen"
    for line in (TEST/"collections-freeze.sha256").read_text().splitlines():
        digest, relative = line.split()
        src, dest = ROOT / relative, frozen / relative
        assert hashlib.sha256(src.read_bytes()).hexdigest() == digest, relative
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(src,dest)
    return frozen


def sample_cases():
    def items(keys):
        return [dict(key=k,ordinal=i+1) for i,k in enumerate(keys)]
    def call(method,keys):
        return dict(method=method,items=items(keys))
    def page(keys):
        return dict(method="check-page",source="/café",items=[
            dict(ordinal=i+1,href="href-"+key,target=key) for i,key in enumerate(keys)])
    alphabet = ["", "café", "cafe\u0301", "α", "你好"]
    many = [f"entry-{i}" for i in range(90)]
    doc = json.loads(run(os.getenv("SXML","sxml"),"transform",ROOT/"citations/document.xsl",TEST/"citations/article.xml"))
    return {
        "links":[dict(keys=alphabet+many+["α"],calls=[page([]),page(alphabet+many+["?"]*12)]),
                 dict(keys=[],calls=[page(["α","unknown"])])],
        "citations":[dict(calls=[dict(method="define",items=doc["definitions"]),dict(method="resolve",items=doc["citations"])]),
                     dict(calls=[call("resolve",[]),call("resolve",["α"]),
                                call("define",alphabet+many+["α","entry-70",""]),
                                call("define",["entry-0","new","new"]),
                                call("resolve",["new","missing","missing","entry-89",""]),
                                call("define",["missing"]),call("resolve",["missing"])]),
                     dict(calls=[call("resolve",["missing","new"])])]
    }


def oracle(tmp, app, cases):
    path = tmp/"oracle.json"
    for seq in cases:
        previous = []
        for call in seq["calls"]:
            fixture = dict(keys=seq["keys"],source=call["source"],links=call["items"]) if app == "links" else {
                "previous":previous,"items":call["items"],"method":call["method"]}
            path.write_text(json.dumps(fixture))
            call["expected"] = json.loads(run(ROOT/"reference",ROOT/app,path))
            if call["method"] == "define":
                previous.extend(i["key"] for i in call["items"])


def literal(text):
    return '"' + "".join(f"\\x{n:02x}" for n in text.encode()) + '"'


def string_value(text):
    return '{(uint8_t*)' + literal(text) + ',' + str(len(text.encode())) + '}'


def native(tmp, app, out, cases):
    # Generate a normal native caller. All input buffers are borrowed. Compare all
    # returned fields against XQuery before freeing them with the generated API.
    p = "exports_examples_" + ("links_api_" if app == "links" else "citations_catalog_")
    resource = "checker" if app == "links" else "bibliography"
    inp, result = ("link","missing") if app == "links" else ("occurrence","finding")
    code = [f'#include "{app}.h"', '#include <assert.h>','#include <stdlib.h>','#include <string.h>',
            'static size_t live;',
            'void *boundary_alloc(size_t n) { void *p = malloc(n); if (p) ++live; return p; }',
            'void boundary_free(void *p) { if (p) { assert(live); --live; free(p); } }',
            'int main(void) {']
    for sequence in cases:
        code.append('{')
        args = ""
        if app == "links":
            keys = sequence["keys"]
            if keys:
                code.append(f'{app}_string_t data[] = {{'+",".join(map(string_value,keys))+'};')
            code.append(f'{app}_list_string_t keys = {{'+("data" if keys else "NULL")+f',{len(keys)}}};')
            args = "&keys"
        code.extend([f'{p}own_{resource}_t h = {p}constructor_{resource}({args});',
                     f'{p}{resource}_t *r = {p}{resource}_rep(h);'])
        for c in sequence["calls"]:
            code.append('{')
            rows = []
            for item in c["items"]:
                rows.append('{'+','.join('.'+k+'='+ (string_value(v) if isinstance(v,str) else str(v)) for k,v in item.items())+'}')
            if rows:
                code.append(f'{p}{inp}_t data[] = {{'+",".join(rows)+'};')
            code.append(f'{p}list_{inp}_t input = {{'+("data" if rows else "NULL")+f',{len(rows)}}};')
            args = ""
            if app == "links":
                code.append('links_string_t source = '+string_value(c["source"])+';')
                args = "&source,"
            code.extend([f'{p}list_{result}_t out;',
                         f'{p}method_{resource}_{c["method"].replace("-","_")}(r,{args}&input,&out);',
                         f'assert(out.len == {len(c["expected"])});'])
            for i, record in enumerate(c["expected"]):
                for k,v in record.items():
                    field = f"out.ptr[{i}].{k}"
                    if isinstance(v,str):
                        n = len(v.encode())
                        code.append(f'assert({field}.len == {n});')
                        if n:
                            code.append(f'assert(!memcmp({field}.ptr,{literal(v)},{n}));')
                    else:
                        code.append(f'assert({field} == {v}u);')
            code += [f'{p}list_{result}_free(&out);','}']
        code += [f'{p}{resource}_drop_own(h);','assert(live == 0);','}']
    code += ['return 0;','}']
    src = tmp/(app+"-caller.c")
    src.write_text("\n".join(code))
    run("cc","-Wall","-Wextra","-Werror","-std=c11","-I",out,src,out/("lib"+app+".a"),"-o",tmp/"native")
    run(tmp/"native")
    run("cc","-r","-nostdlib","-Wl,--whole-archive",out/("lib"+app+".a"),"-Wl,--no-whole-archive","-o",tmp/"linked.o")
    assert set(run("nm","-u",tmp/"linked.o").split()[1::2]) == {"boundary_alloc","boundary_free"}


def verify(tmp):
    toolkit = frozen_toolkit(tmp)
    for app, cases in sample_cases().items():
        pkg, compiler = ROOT/app, ROOT/"compile"
        if app == "citations":
            compiler = toolkit/"compile"
            pkg = tmp/"application"
            shutil.copytree(ROOT/app,pkg)
            assert all(p.suffix in {".xml",".xsl",".xsd"} for p in pkg.iterdir())
        out = tmp/("build-"+app)
        run(compiler,pkg,"--out",out)
        oracle(tmp,app,cases)
        if app == "citations":
            assert [c["expected"] for c in cases[0]["calls"]] == [
                [{"kind":"duplicate-definition","key":"knuth","ordinal":4}],
                [{"kind":"unresolved-citation","key":"missing","ordinal":2}]]
        native(tmp,app,out,cases)
        fixture = tmp/"calls.json"
        fixture.write_text(json.dumps(cases))
        run("node",TEST/"collections-run.mjs",out/"js"/(app+".js"),fixture,"js")
        run(os.getenv("JCO","jco"),"transpile",out/(app+".wasm"),"--name",app,
            "--instantiation","async","--no-wasi-shim","-q","-o",out/"wasm")
        (out/"wasm/package.json").write_text('{"type":"module"}')
        run("node",TEST/"collections-run.mjs",out/"wasm"/(app+".js"),fixture,"wasm")
        print(app, "agreed with XQuery on native, standalone JS and WebAssembly",flush=True)
    file = pkg/"check.xml"
    original = file.read_text()
    for before, after, diagnostic in [('key="definition.key"','key="definition.ordinal"',"string key, got u32"),
                                      ('<field name="ordinal" from="definition.ordinal"/>','',"missing ['ordinal']"),
                                      ('<add set="defined"','<erase set="defined"', "cvc-complex-type")]:
        file.write_text(original.replace(before,after,1))
        proc = sp.run([compiler,pkg,"--out",tmp/"rejected","--target","native"],capture_output=True,text=True)
        assert proc.returncode and diagnostic in proc.stderr and 'check.xml:' in proc.stderr,(diagnostic,proc.stderr)
    print("Frozen compiler rejected wrong key type, incomplete record, and unsupported operation with XML locations.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        verify(Path(work))
