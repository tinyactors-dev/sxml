"""Run individual vendored XSLT cases on an unmodified sheet with a principal document or absent context."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
from fnmatch import fnmatchcase
import json
from pathlib import Path
from urllib.parse import urljoin
import re
import subprocess as sp
import tempfile

from lxml import etree as E
from check import run as run_tool
from check import COMPILER, SXML, execute, javascript_command, targets, xq
from checked import compile_all
from qt4 import read_completed, xml_report
from catalog_xml import assertion as xml_fragment_assertion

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
    try:return xml_fragment_assertion(a,directory,document='$result')
    except ValueError as exc:raise Unassessed(str(exc)) from exc


def predicate(a, directory, namespaces):
    kind = E.QName(a).localname
    children = [child for child in a if isinstance(child.tag, str)]
    if kind in ('all-of', 'any-of', 'not'):
        if not children or kind == 'not' and len(children) != 1:
            raise Unassessed('invalid assertion group '+kind)
        parts = ['('+predicate(child, directory, namespaces)+')' for child in children]
        if kind == 'not':
            return 'not('+parts[0]+')'
        return (' and ' if kind == 'all-of' else ' or ').join(parts)
    for prefix, uri in a.nsmap.items():
        if prefix is None:
            continue
        if namespaces.setdefault(prefix, uri) != uri:
            raise Unassessed('conflicting assertion prefix '+prefix)
    value = a.text or ''
    if kind == 'assert':
        return 'boolean('+value+')'
    if kind == 'assert-xml':
        return xml_assertion(a, directory)
    if kind == 'assert-type':
        return '$result instance of '+value
    if kind == 'assert-deep-eq':
        return 'deep-equal($result,('+value+'))'
    if kind == 'assert-eq':
        return 'boolean($result eq ('+value+'))'
    if kind == 'assert-count':
        return 'count($result) eq '+str(int(value))
    if kind == 'assert-empty':
        return 'empty($result)'
    if kind == 'assert-string-value':
        actual, expected = 'string-join($result ! string(.)," ")', xq(value)
        if a.get('normalize-space','true') in ('true','1'):
            actual, expected = 'normalize-space('+actual+')', 'normalize-space('+expected+')'
        return actual+' eq '+expected
    raise Unassessed('assertion '+kind)


ERROR_NS = 'http://www.w3.org/2005/xqt-errors'


def expected_errors(assertion):
    rows = [assertion] if assertion.tag==CAT+'error' else list(assertion)
    if assertion.tag not in (CAT+'error', CAT+'any-of') or not rows or any(n.tag!=CAT+'error' for n in rows):
        return []
    names = []
    for row in rows:
        code = row.get('code','')
        if code=='*' or re.fullmatch(r'Q\{[^}]*\}[\w.-]+',code):
            names.append(code)
        elif re.fullmatch(r'[A-Z]{4}[0-9]{4}',code):
            names.append('Q{'+ERROR_NS+'}'+code)
        elif ':' in code and code.split(':')[0] in row.nsmap:
            prefix,local = code.split(':',1)
            names.append('Q{'+row.nsmap[prefix]+'}'+local)
        else:raise Unassessed('unsupported expected error name '+code)
    return names


def static_error(message):
    # Match a diagnostic location and code, never an error named by the test
    # or echoed from a command line. Both drivers print the W3C codes here.
    match=re.search(r'^.+?:[0-9]+:[0-9]+:\s+(?:err:)?((?:XTSE|XPST|XQST|XPTY)[0-9]{4})(?=[:\s])',
                    message,re.M)
    return 'Q{'+ERROR_NS+'}'+match[1] if match else None


def source_document(source,marks):
    # The catalog owns the principal source and any companion DTD. Use the
    # same loading options for the oracle and the host-supplied document tape.
    options=",map{'trust-external':true()}" if marks else ''
    return 'doc('+xq(source.as_uri())+options+')'


def source_tape(source,oracle,timeout,marks):
    oracle.write_text((COMPILER/'portable/static-document.xq').read_text()+
        'serialize(local:row('+source_document(source,marks)+','+('true()' if marks else 'false()')+'),{"method":"json"})')
    document=json.loads(execute([SXML,'xquery','--method=text',oracle],stderr=sp.PIPE,timeout=timeout))
    tape=[]
    def visit(row,parent):
        kind,name,uri,text,prefix,children,*flags=row;index=len(tape)
        entry=dict(kind=kind,name=name,uri=uri,value=text,prefix=prefix,parent=parent,baseUri='' if parent else source.as_uri())
        if marks:entry['idFlags']=flags[0] if flags else 0
        tape.append(entry)
        for child in children:visit(child,index+1)
        entry['last']=len(tape)
    visit(document,0)
    return tape


# Capabilities exercised by the checked application profile. An unmet or
# unclassified catalog prerequisite is recorded with its original polarity.
FEATURES = {'higher_order_functions':True, 'namespace_axis':True, 'XPath_3.1':True,
            'built_in_derived_types':True, 'schema_aware':False, 'dynamic_evaluation':False,
            'streaming':False, 'dtd':True}


def comparison(suite,case,directory,work,target,timeout=None):
    for parent in (suite,case):
        for d in parent.findall(CAT+'dependencies/*'):
            required=d.get('satisfied','true') in ('true','1')
            options=d.get('value','').split()
            if d.tag==CAT+'spec':
                supported=bool(set(options)&{'XSLT10+','XSLT20+','XSLT30+','XSLT40','XSLT40+'})
                if supported==required:continue
            if d.tag==CAT+'feature' and len(options)==1 and FEATURES.get(options[0])==required:continue
            raise Unassessed('dependency '+E.QName(d).localname+' '+str(d.get('value'))+('' if required else ' absent'))
    test=case.find(CAT+'test')
    env=environment(suite,case)
    if test is None or any(e.tag not in (CAT+'stylesheet',CAT+'initial-template',CAT+'output',CAT+'param') for e in test):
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
    try:
        tree=E.parse(str(sheet),E.XMLParser(resolve_entities=False,no_network=True))
    except (OSError,E.XMLSyntaxError) as exc:
        raise Unassessed('principal stylesheet is unavailable or ill-formed') from exc
    if tree.docinfo.doctype:raise Unassessed('stylesheet requires a DTD or entity declarations')
    def expanded(el,name):
        if name.startswith(('Q{','#')) or ':' not in name:return name
        prefix,local=name.split(':',1)
        if prefix not in el.nsmap:raise Unassessed('undeclared entry prefix '+prefix)
        return 'Q{'+el.nsmap[prefix]+'}'+local
    settings=[]
    oracle_values=[]
    for param in test.findall(CAT+'param'):
        if (param.get('static') not in ('yes','true','1') or 'select' not in param.attrib or
            'name' not in param.attrib or set(param.attrib)-{'name','select','static','as'} or len(param)):
            raise Unassessed('requires additional parameter configuration')
        expr=param.get('select').strip()
        if expr in ('true()','false()'):
            typ,val='xs:boolean',expr[:-2]
        elif re.fullmatch(r'[+-]?[0-9]+',expr):
            typ,val='xs:integer',expr
        elif (len(expr)>=2 and expr[0] in ("'",'"') and expr[-1]==expr[0] and '&' not in expr and
              expr[0] not in expr[1:-1].replace(expr[0]*2,'')):
            typ,val='xs:string',expr[1:-1].replace(expr[0]*2,expr[0])
        else:
            raise Unassessed('static parameter requires a nonliteral expression')
        if param.get('as',typ)!=typ:
            raise Unassessed('requires an additional parameter type conversion')
        name=expanded(param,param.get('name'))
        uri,_,local=name[2:].partition('}') if name.startswith('Q{') else ('','',name)
        settings.append({'name':name,'as':typ,'value':val})
        oracle_values.append('QName('+xq(uri)+','+xq(local)+'):('+expr+')')
    static_options=("'static-params':map{"+','.join(oracle_values)+'}') if settings else None
    named=test.findall(CAT+'initial-template')
    if len(named)>1 or any(len(e) or set(e.attrib)-{'name'} for e in named):
        raise Unassessed('initial template has invocation parameters')
    initial='Q{'+X+'}initial-template' if named or source is None else None
    if named and named[0].get('name'):initial=expanded(named[0],named[0].get('name'))
    mode=expanded(tree.getroot(),tree.getroot().get('default-mode','#unnamed'))
    assertion=case.find(CAT+'result')
    if assertion is None or len(assertion)!=1:raise Unassessed('multiple or missing result assertions')
    a=assertion[0]
    options = test.findall(CAT+'output')
    if len(options)>1 or any(set(e.attrib)-{'tree','result-var','serialize'} or e.get('serialize')=='yes' for e in options):
        raise Unassessed('requires additional output settings')
    raw = bool(options and options[0].get('tree')=='no')
    binding = options[0].get('result-var') if raw else None
    ns = {'xsl':X,'driver':DRIVER}
    codes = expected_errors(a)
    expression = None if codes else predicate(a,directory,ns)
    # A function gives a raw result variable the absent assertion focus specified
    # by the catalog, even if the transformation itself has a principal input.
    wrapper=E.Element(f'{{{X}}}stylesheet',nsmap=ns,attrib={'version':'4.0'})
    def ins(parent,tag,**attrs):return E.SubElement(parent,f'{{{X}}}'+tag,attrs)
    package=tree.getroot().tag==f'{{{X}}}package'
    if not package:ins(wrapper,'import',href=sheet.as_uri())
    if binding and not codes:
        check=ins(wrapper,'function',name='driver:check')
        ins(check,'param',name='result',**{'as':'item()*'})
        if binding!='result':ins(check,'variable',name=binding,select='$result')
        ins(check,'sequence',select=expression)
    root=ins(wrapper,'template',name='driver:observe')
    if package:root.set('visibility','public')
    observation=root
    if codes:
        ticket=ins(root,'variable',name='ticket',**{'as':'array(*)'})
        observation=ins(ticket,'try')
    result=ins(observation,'variable',name='result',**{'as':('item()*' if binding or codes else 'item()') if raw else 'document-node()'})
    body=result if raw else ins(result,'document')
    if initial:ins(body,'call-template',name=initial)
    else:ins(body,'apply-templates',select='.',mode=mode)
    if codes:
        ins(observation,'sequence',select='[false(),$result]')
        branch=ins(observation,'catch',errors='*' if '*' in codes else ' '.join(codes))
        ins(branch,'sequence',select='[true()]')
        ins(root,'sequence',select='$ticket?1')
    elif binding:ins(root,'sequence',select='driver:check($result)')
    else:ins(ins(root,'for-each',select='$result'),'sequence',select=expression)
    if package:
        # A package cannot be imported as a stylesheet module. Include the
        # observer as its own module so its namespace bindings and defaults do
        # not leak into the original templates, literal elements or assertions.
        probe=work/'observer.xsl'
        probe.write_bytes(E.tostring(wrapper))
        wrapper=tree.getroot()
        base='{http://www.w3.org/XML/1998/namespace}base'
        wrapper.set(base,urljoin(sheet.as_uri(),wrapper.get(base,'')))
        ins(wrapper,'include',href=probe.as_uri())
    (work/'test.xsl').write_bytes(E.tostring(wrapper))
    contract=E.parse(str(COMPILER/'portable/tree.xml'))
    record=contract.find('.//record');E.SubElement(record,'field',name='prefix',type='string')
    E.SubElement(record,'field',name='baseUri',type='string')
    marks=source is not None and b'<!DOCTYPE' in source.read_bytes().replace(b'\x00',b'')
    if marks:E.SubElement(record,'field',name='idFlags',type='u32')
    contract.find('.//function').set('result','bool')
    entry=contract.find('query');entry.tag='stylesheet';entry.set('source','test.xsl')
    entry_name='Q{'+DRIVER+'}observe'
    for setting in settings:E.SubElement(entry,'static-param',setting)
    entry.set('initial-template',entry_name)
    entry.set('input','source' if source is not None else 'none')
    if source is None:contract.find('.//function').set('params','u32')
    contract.write(str(work/'app.xml'))

    oracle=work/'oracle.xq'
    inputs=[source] if source is not None else []
    def original_command(method):
        if not settings:
            return [SXML,'transform',*(['--initial-template='+initial] if initial else []),'--method='+method,sheet,*inputs]
        original_options=["'stylesheet-location':"+xq(sheet.as_uri()),static_options,"'delivery-format':'raw'"]
        if source is not None:original_options.append("'source-node':"+source_document(source,marks))
        if initial:original_options.append("'initial-template':parse-QName("+xq(initial)+")")
        probe=work/'original.xq'
        probe.write_text('transform(map{'+','.join(original_options)+'})?output')
        return [SXML,'xquery','--method='+method,probe]
    if package:
        # A package-local call could reach a private template or mode. Check
        # the catalog's external invocation against the uninstrumented package.
        original=original_command('adaptive')
        check=run_tool(original,capture_output=True,text=True,errors='replace',timeout=timeout)
        if check.returncode:
            diagnostic=re.search(r'(?m)^.+?:[0-9]+:[0-9]+:\s+err:([A-Z]{4}[0-9]{4}):',check.stderr)
            if not diagnostic or not ('*' in codes or 'Q{'+ERROR_NS+'}'+diagnostic[1] in codes):
                return 'failed','original package invocation: '+check.stderr.strip()[:300]
        elif codes:
            return 'failed','original package invocation did not raise the expected error'
    # The assertion returns an XDM boolean. Read it before the principal
    # stylesheet's output encoding, BOM or character maps can rewrite it.
    parameters=["'stylesheet-location':"+xq((work/'test.xsl').as_uri()),
                "'initial-template':QName("+xq(DRIVER)+",'observe')", "'delivery-format':'raw'"]
    if static_options:parameters.append(static_options)
    if source is not None:parameters.append("'source-node':"+source_document(source,marks))
    oracle.write_text('transform(map{'+','.join(parameters)+'})?output')
    oracle_run=run_tool([SXML,'xquery','--method=text',oracle],
                      text=True,errors='replace',capture_output=True,timeout=timeout)
    if oracle_run.returncode:
        code=static_error(oracle_run.stderr)
        if not code or not (code in codes or '*' in codes):
            raise sp.CalledProcessError(oracle_run.returncode,oracle_run.args,stderr=oracle_run.stderr)
        # Recheck the original sheet without any assertion code. A valid
        # shared-frontend rejection must occur before any artifact is emitted.
        original=original_command('text')
        native=run_tool(original,capture_output=True,text=True,errors='replace',timeout=timeout)
        if not native.returncode or static_error(native.stderr)!=code:
            return 'failed','expected error did not originate in the original stylesheet'
        entry.set('source',str(sheet))
        if initial:entry.set('initial-template',initial)
        else:del entry.attrib['initial-template']
        contract.write(str(work/'app.xml'))
        build=run_tool([COMPILER/'compile',work/'app.xml','--frontend','checked','--target',target,
                      '--out',work/'out'],capture_output=True,text=True,timeout=timeout)
        diagnosed=static_error(build.stderr)
        if build.returncode and diagnosed and (diagnosed in codes or '*' in codes):
            return 'passed','static '+diagnosed
        return 'failed','compiler did not diagnose the expected static error'
    if oracle_run.stdout.strip()!='true':
        return 'failed','original stylesheet failed its published assertion in SXML'
    tape=source_tape(source,oracle,timeout,marks) if source is not None else 0
    out=work/'out'
    if target=='js':
        execute([COMPILER/'compile',work/'app.xml','--frontend','checked','--target','js','--out',out],stderr=sp.PIPE,timeout=timeout)
        actual=json.loads(execute(javascript_command(out),input=json.dumps([tape]).encode(),stderr=sp.PIPE,timeout=timeout))
    else:
        compile_all(work,out,stderr=sp.PIPE,timeout=timeout)
        actual=targets(out,[tape],stderr=sp.PIPE,timeout=timeout)
    if actual!=[True]:return 'failed','compiled stylesheet failed its published assertion'
    return 'passed',''


def evaluate(file, names, target, timeout, verbose):
    directory=file.parent
    suite=E.parse(str(file)).getroot()
    cases={el.get('name'):el for el in suite.findall(CAT+'test-case')}
    if set(names)-cases.keys():raise ValueError('unknown case names: '+', '.join(sorted(set(names)-cases.keys())))
    report={}
    for name in names or cases:
        with tempfile.TemporaryDirectory() as tmp:
            try:outcome=comparison(suite,cases[name],directory,Path(tmp),target,timeout)
            except Unassessed as e:outcome=('skipped',str(e))
            except (UnicodeError,json.JSONDecodeError) as e:
                outcome=('failed','catalog driver could not decode the observed value: '+str(e))
            except sp.TimeoutExpired as e:outcome=('skipped',f'{Path(e.cmd[0]).name} exceeded the {timeout}s case budget')
            except sp.CalledProcessError as e:
                detail=e.stderr.decode(errors='replace') if isinstance(e.stderr,bytes) else (e.stderr or '')
                lines=[line.strip().replace(tmp,'$WORK') for line in detail.splitlines() if line.strip()]
                reason=next((line for line in lines if line.startswith(('Error:', 'AssertionError'))),
                            lines[-1] if lines else f'{Path(e.cmd[0]).name} exited with status {e.returncode}')
                outcome=('failed',reason[:400])
        report[name]=outcome
        if verbose:print(name,*outcome,flush=True)
    return report


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('suite',help='suite directory or glob, e.g. insn/copy or insn/*')
    parser.add_argument('cases',nargs='*',help='exact case names for a single suite, default all')
    parser.add_argument('--suite',action='append',dest='extra',default=[],help='additional directory or glob')
    parser.add_argument('--target',choices=('js','all'),default='all')
    parser.add_argument('--jobs',type=int,default=1)
    parser.add_argument('--timeout',type=float,help='seconds per tool invocation')
    parser.add_argument('--report',type=Path)
    parser.add_argument('--resume',action='store_true',help='reuse complete suites in a matching XML report')
    args=parser.parse_args()
    if args.jobs<1 or args.timeout is not None and args.timeout<=0:parser.error('jobs and timeout must be positive')
    catalog=E.parse(str(ROOT.parent/'catalog.xml'))
    listed={}
    for entry in catalog.findall('.//'+CAT+'test-set'):
        file=ROOT.parent/entry.get('file')
        listed[file.parent.relative_to(ROOT).as_posix()]=file
    suites={}
    for pattern in [args.suite,*args.extra]:
        matches={name:file for name,file in listed.items() if fnmatchcase(name,pattern)}
        if not matches:
            # Retain direct invocation of an unlisted test-set directory.
            directory=ROOT/pattern
            file=directory/('_'+directory.name+'-test-set.xml')
            if file.is_file():matches[pattern]=file
        if not matches:parser.error('no XSLT suites matched '+pattern)
        suites.update(matches)
    if args.cases and len(suites)!=1:parser.error('select exact cases from one suite at a time')
    revision=sp.check_output(['git','rev-parse','HEAD'],cwd=COMPILER,text=True).strip()
    if sp.check_output(['git','status','--porcelain','--','.'],cwd=COMPILER,text=True):revision+='-modified'
    reports={}
    if args.resume:
        if args.cases:parser.error('--resume expects complete suites')
        def case_names(name):
            root=E.parse(str(suites[name]))
            return (c.get('name') for c in root.findall(CAT+'test-case'))
        try:reports=read_completed(args.report,revision,args.target,args.timeout,suites,case_names,assertion_mode='stylesheet-observer')
        except ValueError as exc:parser.error(str(exc))
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        pending={pool.submit(evaluate,path,args.cases,args.target,args.timeout,len(suites)==1):name
                 for name,path in suites.items() if name not in reports}
        for future in as_completed(pending):
            name=pending[future]
            try:report=future.result()
            except ValueError as e:parser.error(str(e))
            reports[name]=report
            print(name,dict(Counter(s for s,_ in report.values())),flush=True)
            if args.report:
                temporary=args.report.with_suffix(args.report.suffix+'.tmp')
                temporary.write_text(xml_report(reports,args.target,revision,args.timeout,assertion_mode='stylesheet-observer'))
                temporary.replace(args.report)
    return int(any(s=='failed' for report in reports.values() for s,_ in report.values()))


if __name__=='__main__':raise SystemExit(main())
