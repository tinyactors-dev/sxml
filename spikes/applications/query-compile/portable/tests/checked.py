"""Cross-check the shared semantic frontend and every artifact it produces."""
from pathlib import Path
import subprocess as sp
import tempfile
from xml.etree import ElementTree as E
from check import APPS, COMPILER, TEST, cases, execute, reference, targets
from documents import tape


def compile_all(source, out, *, stderr=None, timeout=None):
    execute([COMPILER/'compile',source,'--frontend','checked','--target','all','--out',out,'--emit-ir'],stderr=stderr,timeout=timeout)
    assert (out/'semantic.xml').is_file()
    execute(['cc','-I',out,TEST/'native.c',out/'libapp.a','-o',out/'native'],stderr=stderr,timeout=timeout)
    assert not any(line.strip().startswith('U ') for line in execute(['nm','-u',out/'libapp.a'],text=True,timeout=timeout).splitlines())


def prototypes(work):
    for name,inputs in cases().items():
        out=COMPILER/'build/checked'/name
        compile_all(APPS[name],out)
        assert targets(out,inputs)==reference(APPS[name],inputs,work),name
        print(f'{name}: {len(inputs)} checked-IR comparisons with SXML on native C, JS and Wasm',flush=True)


def language(work):
    demo=COMPILER/'examples/checked'
    inputs=[
        '<article><cite ref=" a "/><cite ref="b"/><cite ref=" b"/><cite/><cite ref="猫"/><cite ref="b"/><definition id="a"/></article>',
        '<article><cite ref=""/><section><cite ref="a&#9;b"/><cite ref="𐐷"/><cite ref="  " /></section></article>',
        '<article/>',
    ]
    for name in ('citations','functions'):
        out=work/name;query=demo/(name+'.xq');compile_all(query,out)
        actual=targets(out,list(map(tape,inputs)))
        for result,xml in zip(actual,inputs,strict=True):
            doc=work/'input.xml';doc.write_text(xml)
            raw=execute([COMPILER/'build/frontend',query,doc,'doc','document'],text=True)
            assert result==[bytes.fromhex(line).decode() for line in raw.splitlines()],(name,result,raw)
        print(name+': checked query matched SXML on all targets',flush=True)
    out=work/'modes';compile_all(demo/'modes',out)
    values=targets(out,list(map(tape,inputs)))
    # XSLT's raw result can contain several strings, including an empty one.
    from check import SXML
    for actual,xml in zip(values,inputs,strict=True):
        doc=work/'input.xml';doc.write_text(xml);q=work/'reference.xq'
        sheet=(demo/'modes/rules.xsl').as_uri()
        q.write_text('serialize(array{transform(map{"stylesheet-node":doc("'+sheet+'"),"source-node":doc("'+
                     doc.as_uri()+'"),"delivery-format":"raw"})?output},map{"method":"json"})')
        import json
        assert actual==json.loads(execute([SXML,'xquery','--method=text',q]))
    print('named modes and overlapping template priorities matched SXML on all targets',flush=True)
    # Independent exact arithmetic, including signed truncation towards zero.
    import random
    rng=random.Random(301)
    numbers=[(0,-3),(2**32-1,2),(2**32,7),(-1,-2),(10**50+7,-10**20+3)]
    for _ in range(25):
        a,b=rng.randrange(-10**30,10**30),rng.randrange(-10**16,10**16) or 1
        numbers.append((a,b))
    out=work/'ints';compile_all(demo/'integers',out)
    got=targets(out,[[str(a),str(b)] for a,b in numbers])
    for (a,b),row in zip(numbers,got,strict=True):
        q=(abs(a)//abs(b))*(-1 if (a<0)!=(b<0) else 1)
        assert row==list(map(str,[a+b,a-b,a*b,q,a-q*b,-a]))+[str(a<b).lower()]
    print('30 signed integer comparisons against Python exact arithmetic on all targets',flush=True)
    out=work/'mixed';compile_all(demo/'mixed',out)
    mixed=['ABC','', '猫 & dog']
    for text,actual in zip(mixed,targets(out,mixed),strict=True):
        from check import xq
        src=(demo/'mixed/main.xq').read_text()
        prolog,body=src.split(';',1)
        query=work/'mixed-oracle.xq'
        query.write_text(prolog.replace('external',':= '+xq(text))+'; serialize(array{'+body+'},map{"method":"json"})')
        assert actual==json.loads(execute([SXML,'xquery','--method=text',query]))
    print('mixed-content construction, attribute values and parent identity matched SXML on all targets',flush=True)
    tree=work/'node-tape';tree.mkdir()
    manifest=E.parse(COMPILER/'portable/tree.xml')
    interface=manifest.find('interface');interface.find('function').set('params','Bindings')
    fields=E.SubElement(interface,'record',name='Bindings')
    E.SubElement(fields,'field',name='label',type='string');E.SubElement(fields,'field',name='doc',type='array:Node')
    manifest.find('query').set('source','main.xq');manifest.write(tree/'app.xml')
    (tree/'main.xq').write_text('declare variable $doc as document-node() external; '
                               'declare variable $label as xs:string external; '
                               'for $n in ($doc/r/node() | $doc/r/x) return concat(($label,":"),string($n))')
    rows=[(0,0,8,'','abc'),(1,1,8,'r','abc'),(3,2,3,'','a'),(4,2,4,'','note'),
          (5,2,5,'p','message'),(1,2,7,'x','b'),(3,6,7,'','b'),(3,2,8,'','c')]
    data=[dict(kind=k,parent=p,last=e,name=n,uri='',value=v) for k,p,e,n,v in rows]
    out=work/'node-out';compile_all(tree,out)
    assert targets(out,[dict(doc=data,label='v')])==[['v:a','v:note','v:message','v:b','v:c']]
    print('two external bindings and a mixed-node document tape preserved document order on all targets',flush=True)
    bad=work/'dynamic';bad.mkdir()
    manifest=E.parse(demo/'modes/app.xml');manifest.find('stylesheet').set('source','dynamic.xsl')
    # Resolve relative include from the original app before moving the manifest.
    for inc in manifest.iter('include'):
        inc.set('source',str((demo/'modes'/inc.get('source')).resolve()))
    manifest.write(bad/'app.xml')
    (bad/'dynamic.xsl').write_text('<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">'
                                  '<xsl:template match="/"><xsl:evaluate xpath="string(.)"/></xsl:template></xsl:stylesheet>')
    for target in ('native','js','wasm'):
        attempt=sp.run([COMPILER/'compile',bad,'--target',target],capture_output=True,text=True)
        assert attempt.returncode and 'dynamic evaluation is unsupported' in attempt.stderr
    assert not (bad/'build/compiled').exists()


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        prototypes(Path(tmp))
        language(Path(tmp))
