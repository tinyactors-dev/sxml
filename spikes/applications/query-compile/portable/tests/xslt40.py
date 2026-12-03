"""Run individual vendored XSLT cases on an unmodified sheet with a principal document or absent context."""
import argparse
from collections import Counter
import json
from pathlib import Path
import subprocess as sp
import tempfile

from lxml import etree as E
from check import COMPILER, SXML, execute, javascript_command, targets, xq
from checked import compile_all
from qt4 import xml_report

ROOT=COMPILER.parents[2]/'third_party/xslt40-test/tests'
CAT='{http://www.w3.org/2012/10/xslt-test-catalog}'
X='http://www.w3.org/1999/XSL/Transform'
DRIVER='urn:sxml:test:initial-mode'


class Unassessed(ValueError):
    pass


def environment(suite,case):
    env=case.find(CAT+'environment')
    if env is not None and env.get('ref'):
        name=env.get('ref')
        env=suite.find(f"{CAT}environment[@name='{name}']")
        if env is None:raise Unassessed('unresolved environment '+name)
    return [] if env is None else list(env)


def source_file(src,directory,work):
    if src is None:return None
    if set(src.attrib)-{'role','file'}:raise Unassessed('additional source configuration')
    if src.get('file'):return (directory/src.get('file')).resolve()
    content=src.find(CAT+'content')
    if content is None or len(content):raise Unassessed('unsupported inline context document')
    path=work/'input.xml';path.write_text(content.text or '')
    return path


def xml_assertion(a,directory):
    raw=(directory/a.get('file')).read_bytes() if a.get('file') else (a.text or '').encode()
    try:
        # The catalog permits the untyped deep-equal comparison. Reserve
        # prefix-sensitive, comment and PI fixtures for a lexical XML adapter.
        tree=E.fromstring(raw,E.XMLParser(resolve_entities=False,no_network=True))
    except E.XMLSyntaxError as exc:
        raise Unassessed('expected XML needs fragment or entity handling') from exc
    if tree.getroottree().docinfo.doctype or tree.xpath('//comment() | //processing-instruction()'):
        raise Unassessed('expected XML includes DTD, comment or PI')
    if a.get('ignore-prefixes')!='true' and any(n.nsmap for n in tree.iter()):
        raise Unassessed('prefix-sensitive XML assertion')
    return 'deep-equal(.,parse-xml('+xq(E.tostring(tree,encoding='unicode',with_tail=False))+'))'


def source_tape(source,oracle):
    oracle.write_text((COMPILER/'portable/static-document.xq').read_text()+
        'serialize(local:row(doc('+xq(source.as_uri())+')),{"method":"json"})')
    document=json.loads(execute([SXML,'xquery','--method=text',oracle],stderr=sp.PIPE))
    tape=[]
    def visit(row,parent):
        kind,name,uri,text,prefix,children=row;index=len(tape)
        entry=dict(kind=kind,name=name,uri=uri,value=text,prefix=prefix,parent=parent)
        tape.append(entry)
        for child in children:visit(child,index+1)
        entry['last']=len(tape)
    visit(document,0)
    return tape


def comparison(suite,case,directory,work,target):
    for parent in (suite,case):
        for d in parent.findall(CAT+'dependencies/*'):
            if d.tag!=CAT+'spec' or d.get('value') not in ('XSLT10+','XSLT20+','XSLT30+','XSLT40','XSLT40+'):
                raise Unassessed('dependency '+E.QName(d).localname+' '+str(d.get('value')))
    test=case.find(CAT+'test')
    env=environment(suite,case)
    if test is None or any(e.tag not in (CAT+'stylesheet',CAT+'initial-template') for e in test):
        raise Unassessed('requires additional test invocation settings')
    if any(e.tag not in (CAT+'source',CAT+'stylesheet') for e in env):
        raise Unassessed('requires additional environment settings')
    sources=[e for e in env if e.tag==CAT+'source']
    if len(sources)>1 or any(e.get('role')!='.' for e in sources):
        raise Unassessed('requires an environment other than one context document')
    source=source_file(sources[0] if sources else None,directory,work)
    sheets=[e for e in [*test,*env] if e.tag==CAT+'stylesheet']
    if len(sheets)!=1 or set(sheets[0].attrib)!={'file'}:
        raise Unassessed('requires one principal stylesheet')
    sheet=(directory/sheets[0].get('file')).resolve()
    tree=E.parse(str(sheet),E.XMLParser(resolve_entities=False,no_network=True))
    if tree.docinfo.doctype:raise Unassessed('stylesheet requires a DTD or entity declarations')
    def expanded(el,name):
        if name.startswith(('Q{','#')) or ':' not in name:return name
        prefix,local=name.split(':',1)
        if prefix not in el.nsmap:raise Unassessed('undeclared entry prefix '+prefix)
        return 'Q{'+el.nsmap[prefix]+'}'+local
    named=test.findall(CAT+'initial-template')
    if len(named)>1 or any(len(e) or set(e.attrib)-{'name'} for e in named):
        raise Unassessed('initial template has invocation parameters')
    initial='Q{'+X+'}initial-template' if named or source is None else None
    if named and named[0].get('name'):initial=expanded(named[0],named[0].get('name'))
    mode=expanded(tree.getroot(),tree.getroot().get('default-mode','#unnamed'))
    assertion=case.find(CAT+'result')
    if assertion is None or len(assertion)!=1:raise Unassessed('multiple or missing result assertions')
    a=assertion[0]
    if a.tag==CAT+'assert-xml':expression=xml_assertion(a,directory)
    elif a.tag==CAT+'assert':expression='boolean('+a.text+')'
    else:raise Unassessed('assertion '+E.QName(a).localname)
    ns={k:v for k,v in a.nsmap.items() if k is not None}
    if 'driver' in ns:raise Unassessed('assertion uses driver prefix')
    # Observe the original entry point from a separately named template.
    # Global focus stays absent when a catalog invocation supplies no input.
    wrapper=E.Element(f'{{{X}}}stylesheet',nsmap={**ns,'xsl':X,'driver':DRIVER},attrib={'version':'4.0'})
    def ins(parent,tag,**attrs):return E.SubElement(parent,f'{{{X}}}'+tag,attrs)
    ins(wrapper,'import',href=sheet.as_uri())
    root=ins(wrapper,'template',name='driver:observe')
    result=ins(root,'variable',name='result',**{'as':'document-node()'})
    doc=ins(result,'document')
    if initial:ins(doc,'call-template',name=initial)
    else:ins(doc,'apply-templates',select='.',mode=mode)
    ins(ins(root,'for-each',select='$result'),'sequence',select=expression)
    (work/'test.xsl').write_bytes(E.tostring(wrapper))
    contract=E.parse(str(COMPILER/'portable/tree.xml'))
    record=contract.find('.//record');E.SubElement(record,'field',name='prefix',type='string')
    contract.find('.//function').set('result','bool')
    entry=contract.find('query');entry.tag='stylesheet';entry.set('source','test.xsl')
    entry_name='Q{'+DRIVER+'}observe'
    entry.set('initial-template',entry_name)
    entry.set('input','source' if source is not None else 'none')
    if source is None:contract.find('.//function').set('params','u32')
    contract.write(str(work/'app.xml'))

    oracle=work/'oracle.xq'
    inputs=[source] if source is not None else []
    if execute([SXML,'transform','--initial-template='+entry_name,'--method=text',work/'test.xsl',*inputs],
               text=True,stderr=sp.PIPE).strip()!='true':
        return 'failed','original stylesheet failed its published assertion in SXML'
    tape=source_tape(source,oracle) if source is not None else 0
    out=work/'out'
    if target=='js':
        execute([COMPILER/'compile',work/'app.xml','--frontend','checked','--target','js','--out',out],stderr=sp.PIPE)
        actual=json.loads(execute(javascript_command(out),input=json.dumps([tape]).encode(),stderr=sp.PIPE))
    else:
        compile_all(work,out,stderr=sp.PIPE)
        actual=targets(out,[tape],stderr=sp.PIPE)
    if actual!=[True]:return 'failed','compiled stylesheet failed its published assertion'
    return 'passed',''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('suite',help='suite directory, e.g. insn/copy')
    parser.add_argument('cases',nargs='*',help='exact catalog case names, default all')
    parser.add_argument('--target',choices=('js','all'),default='all')
    parser.add_argument('--report',type=Path)
    args=parser.parse_args()
    directory=ROOT/args.suite
    doc=E.parse(str(directory/('_'+directory.name+'-test-set.xml'))).getroot()
    cases={el.get('name'):el for el in doc.findall(CAT+'test-case')}
    if set(args.cases)-cases.keys():parser.error('unknown case names')
    revision=sp.check_output(['git','rev-parse','HEAD'],cwd=COMPILER,text=True).strip()
    if sp.check_output(['git','status','--porcelain','--','.'],cwd=COMPILER,text=True):revision+='-modified'
    report={}
    for name in args.cases or cases:
        with tempfile.TemporaryDirectory() as tmp:
            try:outcome=comparison(doc,cases[name],directory,Path(tmp),args.target)
            except Unassessed as e:outcome=('skipped',str(e))
            except sp.CalledProcessError as e:
                detail=e.stderr.decode(errors='replace') if isinstance(e.stderr,bytes) else (e.stderr or '')
                lines=[line.strip() for line in detail.splitlines() if line.strip()]
                reason=next((line for line in lines if line.startswith(('Error:', 'AssertionError'))),
                            lines[-1] if lines else f'{Path(e.cmd[0]).name} exited with status {e.returncode}')
                outcome=('failed',reason[:400])
        report[name]=outcome
        print(name,*outcome,flush=True)
        if args.report:args.report.write_text(xml_report({args.suite:report},args.target,revision))
    print(dict(Counter(s for s,_ in report.values())))
    return int(any(s=='failed' for s,_ in report.values()))


if __name__=='__main__':raise SystemExit(main())
