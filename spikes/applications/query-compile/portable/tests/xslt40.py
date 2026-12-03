"""Run individual vendored XSLT cases on an unmodified sheet with one document input."""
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


def source_file(suite,case,directory,work):
    env=case.find(CAT+'environment')
    if env is not None and env.get('ref'):
        env=suite.find(f"{CAT}environment[@name='{env.get('ref')}']")
    if env is None or len(env)!=1 or env[0].tag!=CAT+'source' or env[0].get('role')!='.':
        raise Unassessed('requires an environment other than one context document')
    src=env[0]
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


def comparison(suite,case,directory,work,target):
    for parent in (suite,case):
        for d in parent.findall(CAT+'dependencies/*'):
            if d.tag!=CAT+'spec' or d.get('value') not in ('XSLT10+','XSLT20+','XSLT30+','XSLT40','XSLT40+'):
                raise Unassessed('dependency '+E.QName(d).localname+' '+str(d.get('value')))
    test=case.find(CAT+'test')
    if test is None or len(test)!=1 or test[0].tag!=CAT+'stylesheet' or set(test[0].attrib)!={'file'}:
        raise Unassessed('requires additional test invocation settings')
    sheet=(directory/test[0].get('file')).resolve()
    tree=E.parse(str(sheet),E.XMLParser(resolve_entities=False,no_network=True))
    if tree.docinfo.doctype:raise Unassessed('stylesheet requires a DTD or entity declarations')
    if tree.getroot().get('default-mode','#unnamed')!='#unnamed':
        raise Unassessed('source stylesheet has its own default mode')
    source=source_file(suite,case,directory,work)
    assertion=case.find(CAT+'result')
    if assertion is None or len(assertion)!=1:raise Unassessed('multiple or missing result assertions')
    a=assertion[0]
    if a.tag==CAT+'assert-xml':expression=xml_assertion(a,directory)
    elif a.tag==CAT+'assert':expression='boolean('+a.text+')'
    else:raise Unassessed('assertion '+E.QName(a).localname)
    ns={k:v for k,v in a.nsmap.items() if k is not None}
    if 'driver' in ns:raise Unassessed('assertion uses driver prefix')
    # The test sheet keeps its own unnamed mode, including recursive application
    # to the root. The private mode runs just once to observe the result.
    wrapper=E.Element(f'{{{X}}}stylesheet',nsmap={**ns,'xsl':X,'driver':DRIVER},
                      attrib={'version':'4.0','default-mode':'driver:start'})
    def ins(parent,tag,**attrs):return E.SubElement(parent,f'{{{X}}}'+tag,attrs)
    ins(wrapper,'import',href=sheet.as_uri())
    ins(wrapper,'mode',name='driver:start')
    root=ins(wrapper,'template',match='/',mode='driver:start')
    result=ins(root,'variable',name='result',**{'as':'document-node()'})
    ins(ins(result,'document'),'apply-templates',select='.',mode='#unnamed')
    ins(ins(root,'for-each',select='$result'),'sequence',select=expression)
    (work/'test.xsl').write_bytes(E.tostring(wrapper))
    contract=E.parse(str(COMPILER/'portable/tree.xml'))
    record=contract.find('.//record');E.SubElement(record,'field',name='prefix',type='string')
    contract.find('.//function').set('result','bool')
    entry=contract.find('query');entry.tag='stylesheet';entry.set('source','test.xsl')
    contract.write(str(work/'app.xml'))

    oracle=work/'oracle.xq'
    oracle.write_text('transform({"source-node":doc('+xq(source.as_uri())+'),"stylesheet-location":'+
        xq((work/'test.xsl').as_uri())+',"delivery-format":"raw"})?output')
    if execute([SXML,'xquery','--method=text',oracle],text=True,stderr=sp.PIPE).strip()!='true':
        return 'failed','original stylesheet failed its published assertion in SXML'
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
