"""Build independent sources, run real native/JS/Wasm artifacts and the SXML engine."""
import json
import os
from pathlib import Path
import random
import signal
import subprocess as sp
import tempfile
from xml.etree import ElementTree as E

TEST=Path(__file__).parent.resolve()
COMPILER=TEST.parents[1]
SCRATCH=COMPILER.parent
REF=SCRATCH/'boundary-compile'
SXML=os.environ.get('SXML','sxml')
APPS={'argv':SCRATCH/'argv-example/portable', 'links':SCRATCH/'sitemap-link-checker/portable',
      'citations':COMPILER/'examples/portable/citations','h2':REF/'h2/portable',
      'dwarf':REF/'dwarf/portable','codemode':SCRATCH/'codemode/portable'}


def run(cmd, *, timeout=None, input=None, capture_output=False, check=False, **options):
    """On a catalog deadline, stop the compiler and every tool it launched."""
    if timeout is None:
        return sp.run(cmd,input=input,capture_output=capture_output,check=check,**options)
    if capture_output:
        options.update(stdout=sp.PIPE,stderr=sp.PIPE)
    if input is not None:
        options['stdin']=sp.PIPE
    with sp.Popen(cmd,start_new_session=True,**options) as child:
        try:
            stdout,stderr=child.communicate(input,timeout=timeout)
        except sp.TimeoutExpired:
            try:
                os.killpg(child.pid,signal.SIGKILL)
            except ProcessLookupError:
                pass
            child.communicate()
            raise
        completed=sp.CompletedProcess(cmd,child.returncode,stdout,stderr)
    if check:
        completed.check_returncode()
    return completed


def execute(cmd,**kwargs):
    return run(list(map(str,cmd)),stdout=sp.PIPE,check=True,**kwargs).stdout


def build_stateful_references():
    execute([REF/'compile', REF/'h2', '--target','js','--out',REF/'build/h2'])
    # Independent interpreter oracle using the original machine-application format.
    execute([COMPILER/'compile-reference', SCRATCH/'codemode/app.xml', '--target','wasm',
             '--out',SCRATCH/'codemode/build'])


def make(app,out,frontend="auto"):
    execute([COMPILER/'sxml','compile',app,'--frontend',frontend,'--target','all','--out',out,'--emit-ir','--explain'])
    execute([os.environ.get('CC','cc'),'-std=c17','-O2','-I',out,TEST/'native.c',out/'libapp.a','-o',out/'native'])
    assert ' U ' not in execute(['nm','-u',out/'libapp.a'],text=True)


def xq(obj):
    if isinstance(obj,dict):return 'map{'+','.join(xq(k)+':'+xq(v) for k,v in obj.items())+'}'
    if isinstance(obj,list):return '['+','.join(map(xq,obj))+']'
    if isinstance(obj,bool):return 'true()' if obj else 'false()'
    if isinstance(obj,int):return str(obj)
    return '"'+obj.replace('&','&amp;').replace('"','""').replace('\r','&#13;')+'"'


def reference(app,cases,work):
    manifest=E.parse(app/'app.xml').getroot()
    interface,spec=manifest
    src=(app/spec.get('source')).resolve()
    binding=interface.get('input')
    fields=[f.get('name') for f in interface.findall(f"record[@name='{binding}']/field")]
    if spec.tag=='query':
        import re
        ns=re.search(r'module namespace\s+\w+\s*=\s*"([^"]+)"',src.read_text())[1]
        prolog=f'import module namespace c="{ns}" at "{src.as_uri()}";'
        expr=f'c:{interface.get("entry")}('+(','.join('$x?'+k for k in fields) if binding else '$x')+')'
        if interface.find('record[@element]') is not None:
            expr='let $e:='+expr+' return map:merge(for $a in $e/@* return map:entry(local-name($a),string($a)))'
    else:
        prolog=''
        key=E.parse(src).find('{http://www.w3.org/1999/XSL/Transform}param').get('name')
        expr=('transform(map{"stylesheet-node":doc("'+src.as_uri()+'"),"source-node":document{<root/>},'
              '"delivery-format":"raw","stylesheet-params":map{QName("","'+key+'"):$x}})?output')
    query=work/'oracle.xq'
    query.write_text(prolog+'\nserialize(array{for $x in '+xq(cases)+'?* return '+expr+'},map{"method":"json"})')
    return json.loads(execute([SXML,'xquery','--method=text',query],cwd=app))


def javascript_command(out):
    return ['node','--input-type=module','-e',
            'import {readFileSync} from "node:fs";globalThis.WebAssembly=undefined;'
            'const app=await import(process.argv[1]);'
            'console.log(JSON.stringify(JSON.parse(readFileSync(0)).map(x=>app.run(x,1048576))));',
            (out/'app.mjs').as_uri()]


def targets(out,cases,*,stderr=None,timeout=None):
    return json.loads(execute(['node',TEST/'targets.mjs',out],input=json.dumps(cases).encode(),stderr=stderr,timeout=timeout))


def cases():
    rng=random.Random(137)
    token=['','a b','名','-','--','--jobs','0','--jobs=04','--jobs=99','-v','-q']
    argv=[[],*[ [a,b] for a in token for b in token],['--jobs=４'],['--jobs=123'],['--jobs=04','--jobs','2']]
    links=[];articles=[]
    for n in range(16):
        keys=['','/a','/𐐷'][:n%4]
        rows=[{'at':i+1,'href':'relative','target':rng.choice(['','/a','/A','/𐐷'])} for i in range(n)]
        links.append({'keys':keys,'source':'/s','links':rows})
        items=[{'key':r['target'],'ordinal':r['at']} for r in rows]
        articles.append({'definitions':items[::2],'citations':items[1::2]})
    # Both strings yield the same polynomial hash; membership must compare text.
    links.append({'keys':['aˀ','aˀ',''], 'source':'/s', 'links':[
        {'at':1,'href':'hit','target':'aˀ'}, {'at':2,'href':'collision','target':'bƿ'}]})
    h2=[list(bytes(range(i))) for i in range(10)]+[[255]*9,[0,0,8,6,0,128,0,0,7]]+[
        list(rng.randbytes(9)) for _ in range(16)]
    dwarf=[{'bytes':[0]*off+v,'signed':signed,'offset':off} for off in (0,2) for signed in (True,False)
        for v in ([],[0],[1],[127],[128,1],[128,127],[255]*9+[1],[128]*9+[127],[128]*10,[255]*9+[2])]
    vm=[{'phase':p,'signal':s} for p in ('new','running','waiting','done','failed','other')
        for s in ('start','effect','grant','deny','return','other')]
    return dict(argv=argv,links=links,citations=articles,h2=h2,dwarf=dwarf,codemode=vm)


def check(name,inputs,out,temp):
    app=APPS[name]
    package={'argv':SCRATCH/'argv-example','links':SCRATCH/'sitemap-link-checker',
             'citations':REF/'citations'}.get(name,app)
    make(package,out)
    expected=reference(app,inputs,temp)
    actual=targets(out,inputs)
    assert actual==expected,(name,next(((x,a,b) for x,a,b in zip(inputs,actual,expected) if a!=b),None))
    if name=='dwarf':
        for x,r in zip(inputs,actual):
            data=x['bytes'][x['offset']:];signed=x['signed']
            end=next((i+1 for i,b in enumerate(data) if b<128),None)
            if end is None or end>10 or (end==10 and data[9] not in ((0,127) if signed else (0,1))):
                assert r['status']==('truncated' if len(data)<10 else 'overflow')
            else:
                value=sum((b%128)<<(7*i) for i,b in enumerate(data[:end]))
                if signed and data[end-1]&64:value-=1<<(7*end)
                assert [r['status'],r['next'],r['lo'],r['hi']]==['ok',x['offset']+end,value&0xffffffff,(value>>32)&0xffffffff]
    print(f'{name}: {len(inputs)} SXML / native C / standalone JS / Wasm comparisons',flush=True)
    return actual


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        work=Path(tmp)
        for name,inputs in cases().items():
            check(name,inputs,COMPILER/'build/portable'/name,work)
