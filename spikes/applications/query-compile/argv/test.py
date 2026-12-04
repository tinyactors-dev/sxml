"""Differential checks against the actual XQuery/iXML/XSLT pipeline."""
import argparse
import itertools
import json
import os
from pathlib import Path
import shutil
import subprocess as sp
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
APP = ROOT.parent/'argv-example'
SHARED = ROOT.parent/'boundary-compile'
CLI = os.environ.get('SXML','sxml')
CC = os.environ.get('CC','cc')
JS = """
import {readFileSync} from "node:fs";
import {pathToFileURL} from "node:url";
const url = pathToFileURL(process.argv[1]);
const wasm = process.argv[2] === "wasm";
if (!wasm) globalThis.WebAssembly = undefined;
const {instantiate} = await import(url);
const {api} = wasm
    ? await instantiate(path => WebAssembly.compile(readFileSync(new URL(path, url))), {})
    : await instantiate({});
const cases = JSON.parse(readFileSync(0));
console.log(JSON.stringify(cases.map(words => {
    try { const r = api.parse(words); return {tag:"ok",val:{...r,files:Array.from(r.files)}}; }
    catch (e) { if (!e.payload) throw e; return {tag:"err",val:e.payload}; }
})));
"""


def oracle(app, work, cases):
    # Preserve the projection and encoding used by the earlier WIT reference.
    source = (SHARED/'argv/reference.xq').read_text()
    source = source.replace('let $events := pack:parse(json-doc($case)?words?*)',
                            'for $words in json-doc($case)?* let $events := pack:parse($words?*)')
    batch = app/'batch.xq'
    batch.write_text(source)
    path = work/'cases.json'
    path.write_text(json.dumps(cases))
    out = sp.check_output([CLI, 'xquery','--method=text','--param=case='+str(path), batch],cwd=app)
    decoder = json.JSONDecoder()
    results = []
    remaining = out.decode().strip()
    while remaining:
        value, end = decoder.raw_decode(remaining)
        results.append(value)
        remaining = remaining[end:].lstrip()
    assert len(results) == len(cases)
    return results


def compare(app, work, cases, js):
    dest = work/'generated'
    sp.run([ROOT/'compile-reference',app/'app.xml','--target','all' if js else 'native','--out',dest],check=True)
    lib = dest/'libargv.a'
    run = work/'run'
    sp.run([CC,'-std=c17','-Wall','-Wextra','-Werror','-I',dest,HERE/'main.c',lib,'-o',run],check=True)
    expected = oracle(app, work, cases)
    for words, wanted in zip(cases,expected):
        actual = json.loads(sp.check_output([run,*words]))
        assert actual == wanted,(words,actual,wanted)
    if js:
        glue = work/'wasm-runner'
        sp.run([os.environ.get('JCO','jco'),'transpile',dest/'argv.wasm','--instantiation','async',
                '--no-wasi-shim','--name','argv','-q','-o',glue],check=True)
        (glue/'package.json').write_text('{"type":"module"}')
        for script, backend in [(dest/'js/argv.js','js'),(glue/'argv.js','wasm')]:
            actual = json.loads(sp.check_output(['node','--input-type=module','-e',JS,script,backend],
                                                input=json.dumps(cases).encode()))
            assert actual == expected,backend
    obj = work/'all.o'
    sp.run([CC,'-r','-nostdlib','-Wl,--whole-archive',lib,'-Wl,--no-whole-archive','-o',obj],check=True)
    imports = {line.split()[-1] for line in sp.check_output(['nm','-u',obj],text=True).splitlines()}
    assert imports == {'boundary_alloc','boundary_free'},imports
    return expected,run


def change(path, old, new):
    data = path.read_text()
    assert data.count(old) == 1,old
    path.write_text(data.replace(old,new))


def main(js):
    tokens = ['', '  ', '名', '-v', '-', '--', '--jobs', '--jobs=04', '64', '--jobs=４','-q']
    cases = [[], *([t] for t in tokens), *(list(x) for x in itertools.product(tokens, repeat=2)),
             ['--jobs=64','a','--jobs','09','--','--jobs=bad',''],
             ['--jobs=0'],['--jobs=65'],['--jobs=123'],['a\nb','-v','--jobs=1']]
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        app = work/'app'
        shutil.copytree(APP,app,ignore=shutil.ignore_patterns('codegen'))
        _,run = compare(app,work,cases,js)
        assert json.loads(sp.check_output([run,*(['-v']*20000)]))['val'] == {
            'verbose':True, 'jobs':1, 'files':[]}
        # Alter the executable source alone: a new first-priority rule consumes
        # two words, and a different prefix selects the unknown-option branch.
        query = app/'args.xqm'
        change(query,'if ($w eq string($pack:syntax/end/@word)) then',
               'if ($w eq "--") then (<verbose/>, pack:scan($words,$i + 2,$length))\n'
               '      else if ($w eq string($pack:syntax/end/@word)) then')
        change(query,'starts-with($w, "-")','starts-with($w, "+")')
        change(query,'$n gt xs:integer($pack:syntax/jobs/@max)',
               '$n ge xs:integer($pack:syntax/jobs/@max) or $n eq 7')
        variant = [['--','skip','keep'],['+x'],['-x'],['--jobs=1','--jobs=64'],['--jobs=7'],['--jobs=8']]
        got,_ = compare(app,work,variant,js)
        assert got[0]['val'] == {'verbose':True,'jobs':1,'files':[3]}
        assert got[1]['val']['code']=='unknown-option' and got[2]['val']['files']==[1]
        assert got[3]['val']['code']=='jobs-range' and got[4]['val']['code']=='jobs-range'
        assert got[5]['val']['jobs']==8
        change(app/'result.xsl','(@default-jobs, jobs/@value)[last()]','(jobs/@value, @default-jobs)[1]')
        change(app/'count.ixml','digit, digit?', 'digit, digit?, digit?')
        change(app/'app.xml','--jobs','-j')
        changed = [['-j=003','-j','12'],['-j','123'],['-j=0001'],['-j'],['--jobs=3']]
        got,_ = compare(app,work,changed,js)
        assert got[0]['val']['jobs']==3
        change(query,'starts-with($w, "+")','ends-with($w, "+")')
        bad = work/'unsupported'
        failed = sp.run([ROOT/'compile-reference',app/'app.xml','--out',bad],capture_output=True,text=True)
        assert failed.returncode and 'unsupported word predicate' in failed.stderr and not bad.exists(),failed
        change(query,'ends-with($w, "+")','starts-with($w, "+")')
        change(query,'$n ge xs:integer($pack:syntax/jobs/@max)', '$n gt 80')
        failed = sp.run([ROOT/'compile-reference',app/'app.xml','--out',bad],capture_output=True,text=True)
        assert failed.returncode and 'outside the output schema' in failed.stderr and not bad.exists(),failed
        print(f'{len(cases)} baseline + {len(variant)} changed-query cases + {len(changed)} changed-pipeline cases agreed with SXML; '
              f'20,000 words, allocator imports, and unsupported-query check passed.')


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('--js',action='store_true')
    main(args.parse_args().js)
