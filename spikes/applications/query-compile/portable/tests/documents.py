from importlib.util import module_from_spec,spec_from_file_location
from pathlib import Path
from xml.etree import ElementTree as E
from check import COMPILER,TEST,execute,targets

def tape(xml):
    rows=[]
    def name(k):
        uri,_,local=k.rpartition('}')
        return {'uri':uri.lstrip('{'),'name':local}
    def visit(e,parent):
        i=len(rows)+1
        row={**name(e.tag),'parent':parent,'attrs':[{**name(k),'value':v} for k,v in e.attrib.items()]}
        rows.append(row)
        for c in e:visit(c,i)
        row['last']=len(rows)
    visit(E.fromstring(xml),0)
    return rows

def suite(work):
    spec=spec_from_file_location('documents_legacy',COMPILER/'test.py')
    old=module_from_spec(spec);spec.loader.exec_module(old)
    alt=work/'overlap.xq'
    alt.write_text('declare variable $d as document-node() external; $d/root//a//b/@key ! string(.)')
    for query,param,docs in [(old.QUERY,'doc',[old.random_doc(i) for i in range(40)]+['<article><cite/><definition id=""/></article>']),
                              (old.LISTED,'catalog',['<shelf xmlns="urn:books" xmlns:k="urn:keys"><request k:code="x"/><book k:code="x"/></shelf>']),
                              (alt,'d',['<root><a><a><b key="once"/></a><b key="twice"/></a></root>'])]:
        out=COMPILER/'build/portable'/query.stem
        execute([COMPILER/'compile',query,'--target','all','--out',out,'--emit-ir'])
        execute(['cc','-I',out,TEST/'native.c',out/'libapp.a','-o',out/'native'])
        actual=targets(out,list(map(tape,docs)))
        for result,xml in zip(actual,docs,strict=True):
            doc=work/'context.xml';doc.write_text(xml)
            raw=execute([old.FRONT,query,doc,param,'document'],text=True)
            assert result==[bytes.fromhex(line).decode() for line in raw.splitlines()]
        print(f'{query.name}: {len(docs)} SXML document comparisons on all three targets',flush=True)
