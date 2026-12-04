"""Check compiled QT4 expressions on all three targets or standalone JS. SXML runs the assertions.

The carrier preserves supported atomic types, including derived string and integer types,
QNames and binary values, as well as nested maps and array members. A case that
returns another kind is reported as unassessed. Test environments and external
resources need separate drivers. Empty contexts, predefined namespaces and simple parameter
environments and untyped XML source documents are supported. Supply one or more suite paths, e.g. fn/translate.
"""
import argparse
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
import os
import re
from pathlib import Path
from urllib.parse import unquote, urljoin, urlsplit
import subprocess as sp
import tempfile
from xml.etree import ElementTree as E

from check import run as run_tool
from check import COMPILER, SXML, TEST, execute, xq, javascript_command

import sys
sys.path.insert(0,str(COMPILER))
from portable.integer_types import TYPES as INTEGER_TYPES
from portable.string_types import TYPES as STRING_TYPES

# Within each hierarchy tag order is preorder. Descendants must match first.
DERIVED=[*reversed(STRING_TYPES),*reversed(INTEGER_TYPES)]
from portable.calendar_values import TAGS as CALENDAR_TYPES
from portable.durations import TAGS as DURATION_TYPES
TEMPORAL = set(CALENDAR_TYPES) | set(DURATION_TYPES)
LEXICAL_TYPES = set(DERIVED) | TEMPORAL
DERIVED_ENCODER=''.join(f'if ($v instance of xs:{t}) then ("v{t}",fn:concat("s",fn:string($v))) else ' for t in DERIVED)

ROOT=COMPILER.parents[2]/'third_party/qt4tests'
NS='{http://www.w3.org/2010/09/qt-fots-catalog}'
CARRIER='''declare variable $Q{urn:sxml:qt4:carrier}case as xs:integer external;
declare function Q{urn:sxml:qt4:carrier}encode($items as item()*) as xs:string* {
  for $v in $items return
    @derived@if ($v instance of xs:string) then fn:concat("s",fn:string($v))
    else if ($v instance of xs:anyURI) then fn:concat("u",fn:string($v))
    else if ($v instance of xs:untypedAtomic) then fn:concat("t",fn:string($v))
    else if ($v instance of xs:boolean) then fn:concat("b",fn:string($v))
    else if ($v instance of xs:integer) then fn:concat("i",fn:string($v))
    else if ($v instance of xs:decimal) then fn:concat("d",fn:string($v))
    else if ($v instance of xs:float) then fn:concat("f",fn:string($v))
    else if ($v instance of xs:double) then fn:concat("g",fn:string($v))
    else if ($v instance of xs:hexBinary) then fn:concat("h",fn:string($v))
    else if ($v instance of xs:base64Binary) then fn:concat("x",fn:string($v))
    else if ($v instance of xs:QName) then
      ("Q",fn:concat("u",fn:namespace-uri-from-QName($v)),fn:concat("s",fn:string($v)))
    else if ($v instance of xs:anyAtomicType) then
      let $type := fn:type-of($v)
      return if ($type = (@temporal@)) then (fn:concat("v",fn:substring-after($type,":")),fn:concat("s",fn:string($v))) else "?"
    else if ($v instance of array(*)) then
      ("[", for $i in 1 to array:size($v) return ("(",Q{urn:sxml:qt4:carrier}encode($v($i)),")"), "]")
    else if ($v instance of record(*)) then "?"
    else if ($v instance of map(*)) then
      ("{", for $key in map:keys($v) return (Q{urn:sxml:qt4:carrier}encode($key),"(",Q{urn:sxml:qt4:carrier}encode($v($key)),")"), "}")
    else "?"
};
'''.replace('@derived@',DERIVED_ENCODER).replace('@temporal@',','.join(xq('xs:'+t) for t in sorted(TEMPORAL)))
def reconstruct(tokens):
    """Decode self-delimiting carrier words into XQuery for the reference evaluator."""
    constructors = dict(s='string', u='anyURI', t='untypedAtomic', b='boolean',
                        i='integer', d='decimal', f='float', g='double', h='hexBinary', x='base64Binary')
    position = 0

    def take():
        nonlocal position
        if position == len(tokens):
            raise ValueError('truncated collection carrier')
        token = tokens[position]
        position += 1
        return token

    def sequence():
        if take() != '(':
            raise ValueError('expected member sequence')
        members = []
        while position < len(tokens) and tokens[position] != ')':
            members.append(item())
        if take() != ')':
            raise ValueError('unterminated member sequence')
        return '(' + ','.join(members) + ')'

    def item():
        token = take()
        if token.startswith('v') and token[1:] in LEXICAL_TYPES:
            lexical=take()
            if not lexical.startswith('s'):raise ValueError('invalid derived atomic carrier')
            return 'xs:'+token[1:]+'('+xq(lexical[1:])+')'
        if token=='Q':
            uri,lexical=take(),take()
            if not uri.startswith('u') or not lexical.startswith('s'):
                raise ValueError('invalid QName carrier')
            return 'QName('+xq(uri[1:])+','+xq(lexical[1:])+')'
        if token in ('[', '{'):
            array = token == '['
            end = ']' if array else '}'
            entries = []
            while position < len(tokens) and tokens[position] != end:
                entries.append(sequence() if array else item() + ' : ' + sequence())
            if take() != end:
                raise ValueError('unterminated collection')
            return ('[' if array else 'map{') + ','.join(entries) + end
        if token[:1] not in constructors:
            raise ValueError('unknown result carrier token')
        return 'xs:' + constructors[token[0]] + '(' + xq(token[1:]) + ')'

    items = []
    while position < len(tokens):
        items.append(item())
    return ','.join(items)

def assertion(n,directory=None):
    k=n.tag.removeprefix(NS);v=n.text or ''
    if k=='assert-xml':
        from catalog_xml import assertion as xml_assertion
        return xml_assertion(n,directory)
    if k=='assert':
        # A singleton result is also the focus for assertions such as ?get(1,2).
        return f'(if (count($result) eq 1) then $result ! ({v}) else ({v}))'
    if k=='assert-empty':return 'empty($result)'
    if k=='assert-true':return 'deep-equal($result,true())'
    if k=='assert-false':return 'deep-equal($result,false())'
    if k=='assert-type':return '$result instance of '+v
    if k=='assert-eq':return '$result eq ('+v+')'
    if k=='assert-deep-eq':return 'deep-equal($result,('+v+'))'
    if k=='assert-permutation':
        return '($result instance of xs:anyAtomicType*) and deep-equal($result,('+v+'),map{"ordered":false()})'
    if k=='assert-count':return 'count($result) eq '+v
    if k=='assert-string-value':
        text='string-join($result ! string(.)," ")'
        if n.get('normalize-space')=='true':text='normalize-space('+text+')'
        return text+' eq '+xq(v)
    if k in ('all-of','any-of'):return '('+(' and ' if k=='all-of' else ' or ').join(assertion(c,directory) for c in n)+')'
    raise ValueError('assertion '+k)

class StaticSyntaxError(ValueError):
    def __init__(self,code):
        self.code=code
        super().__init__('standalone syntax '+code)


def split_main_module(query, work, timeout, bindings=()):
    """Use SXML's syntax spans to preserve complete declarations and expression text."""
    if not re.search(r'\b(?:declare|import|xquery\s+version)\b',query):
        return '', '', query, False
    raw=query.encode()
    path=work/'standalone-source.xq'
    path.write_bytes(raw)
    run=run_tool([COMPILER/'build/frontend',path,'--query-prolog'],capture_output=True,timeout=timeout)
    if run.returncode:
        diagnostic=re.search(rb'(?<![A-Z0-9])(XPST[0-9]{4}|XQST[0-9]{4})(?![A-Z0-9])',run.stderr)
        if diagnostic:raise StaticSyntaxError(diagnostic.group(1).decode())
        raise ValueError('standalone query syntax unavailable')
    root=E.fromstring(run.stdout)
    body=root.find('body')
    if body is None:raise ValueError('standalone library module')
    if root.find('version') is None and root.find('declaration') is None:return '', '', query, False
    for decl in root.findall('declaration'):
        if decl.get('kind') not in ('variable_declaration','function_declaration','namespace_declaration',
                'item_type_declaration','nominative_record_type_declaration',
                'base_uri_declaration','boundary_space_declaration','ordering_mode_declaration','empty_order_declaration',
                'decimal_format_declaration','default_collation_declaration','construction_declaration','copy_namespaces_declaration'):
            raise ValueError('standalone '+decl.get('kind'))
        if decl.get('external')=='1' and (bindings or decl.get('kind')!='variable_declaration'):
            raise ValueError('standalone external declaration requires environment binding')
    version=root.find('version')
    end=int(version.get('end')) if version is not None else 0
    prefix=raw[:end].decode()
    if prefix and not re.search(r"""['"]4\.0['"]""",prefix):
        raise ValueError('standalone earlier language version')
    start=int(body.get('start'))
    return prefix, raw[end:start].decode(), raw[start:].decode(), any(d.get('kind')=='base_uri_declaration' for d in root.findall('declaration'))


# The generated profile has grounded, untyped documents, a local module
# resolver and no runtime source evaluator. Unknown prerequisites stay visible.
FEATURES = {
    'higherOrderFunctions':True, 'moduleImport':True, 'namespace-axis':True, 'serialization':True,
    'non_unicode_codepoint_collation':True, 'schemaImport':False, 'schemaValidation':False,
    'typedData':False, 'xinclude-option':False, 'infoset-dtd':True, 'dtd-validation-option':False,
    'fn-load-xquery-module':False, 'fn-transform-XSLT':False, 'fn-transform-XSLT30':False,
    'fn-invisible-xml':False, 'binary':False, 'expath-file':False,
}


def unmet(d,specs):
    kind, value = d.get('type'), d.get('value','')
    required = d.get('satisfied','true') not in ('false','0')
    if kind=='spec':available=bool(specs.intersection(value.split()))
    elif kind=='xsd-version':available=value=='1.1'
    elif kind=='feature':available=FEATURES.get(value)
    else:available=None
    if available==required:return None
    return 'dependency '+str(kind)+' '+value+('' if required else ' absent')


def run_set(path,work,report,target,timeout=None,assert_in_target=False,compiler='compile'):
    root=E.parse(path).getroot()
    specs={'XQ40','XQ40+','XP40','XP40+','XQ31+','XP31+','XP30+','XQ30+','XP20+','XQ10+'}
    envs={n.get('name'):(n,base) for doc,base in ((E.parse(ROOT/'catalog.xml').getroot(),ROOT),(root,path.parent))
          for n in doc.findall(NS+'environment')}
    manifest=E.parse(work/'app.xml')
    if assert_in_target:
        manifest.find('./interface/function').set('result','bool')
    manifest.find('query').set('argument','Q{urn:sxml:qt4:carrier}case')
    packaged={n.get('uri') for n in manifest.findall('./interface/resource')}
    def expose(file):
        uri=file.as_uri()
        if uri not in packaged:
            E.SubElement(manifest.find('interface'),'resource',uri=uri,source=str(file))
            packaged.add(uri)
            if file.suffix=='.xml':
                # The native oracle opens catalog-local DTDs and XIncludes.
                # Give the closed application those same fixture resources.
                from lxml import etree
                try:
                    parsed=etree.parse(str(file),etree.XMLParser(load_dtd=False,resolve_entities=False,no_network=True))
                except etree.XMLSyntaxError:
                    parsed=None
                if parsed is not None:
                    refs=[(uri,parsed.docinfo.system_url)]
                    refs.extend((inc.base or uri,inc.get('href')) for inc in
                                parsed.iter('{http://www.w3.org/2001/XInclude}include'))
                    for base,href in refs:
                        if not href:continue
                        base=Path(base).as_uri() if base.startswith('/') else base
                        target=urlsplit(urljoin(base,href))
                        if target.scheme=='file' and not target.netloc:
                            companion=Path(unquote(target.path)).resolve()
                            if companion.is_relative_to(ROOT.resolve()) and companion.is_file():expose(companion)
        return 'doc('+xq(uri)+')'
    def environment(expr,bindings,context):
        if bindings:expr=''.join(bindings)+'return ('+expr+')'
        return context+' ! ('+expr+')' if context else expr
    predefined={'xml':'http://www.w3.org/XML/1998/namespace',
                'fn':'http://www.w3.org/2005/xpath-functions',
                'xs':'http://www.w3.org/2001/XMLSchema',
                'err':'http://www.w3.org/2005/xqt-errors',
                'local':'http://www.w3.org/2005/xquery-local-functions',
                'math':'http://www.w3.org/2005/xpath-functions/math',
                'array':'http://www.w3.org/2005/xpath-functions/array',
                'map':'http://www.w3.org/2005/xpath-functions/map'}
    cases=defaultdict(list);errors={};identity_assertions={}
    for case in root.findall(NS+'test-case'):
        name=case.get('name');test=case.find(NS+'test');res=case.find(NS+'result')
        dependencies=[*root.findall(NS+'dependency'),*case.findall(NS+'dependency')]
        reason=next((why for d in dependencies if (why:=unmet(d,specs))),None)
        env=case.find(NS+'environment');bindings=[];namespaces={};context=None;base=path.parent;has_source=False
        if env is not None:
            if env.get('ref'):
                env,base=envs.get(env.get('ref'),(None,None)) if len(env)==0 else (None,None)
            if env is None:reason='unknown or extended environment'
            else:
                for part in env:
                    if part.tag==NS+'namespace' and set(part.attrib)=={'prefix','uri'}:
                        prefix,uri=part.get('prefix'),part.get('uri')
                        if predefined.get(prefix)==uri:continue
                        if prefix not in predefined and re.fullmatch(r'[A-Za-z_][A-Za-z0-9._-]*',prefix):
                            namespaces[prefix]=uri
                            continue
                    if (part.tag==NS+'source' and part.get('file') and
                            set(part.attrib)<={'file','role','validation'} and part.get('validation','skip')=='skip' and
                            all(child.tag in {NS+'description',NS+'created',NS+'modified'} for child in part)):
                        file=(base/part.get('file')).resolve()
                        role=part.get('role','')
                        if file.is_file():
                            if role=='.' and context is None:context=expose(file)
                            elif re.fullmatch(r'\$[A-Za-z_][A-Za-z0-9._-]*',role):bindings.append('let '+role+' := '+expose(file)+' ')
                            elif not role:expose(file)
                            else:reason='unsupported document role'
                            has_source=True
                            continue
                    if (part.tag==NS+'param' and part.get('select') and
                        set(part.attrib)<={'name','select','declared'} and
                        re.fullmatch(r'[A-Za-z_][A-Za-z0-9._-]*',part.get('name',''))):
                        bindings.append('let $'+part.get('name')+' := ('+part.get('select')+') ')
                    else:reason='environment requires a resource or unsupported context'
        if test is None or test.get('file') or not test.text:reason='external test'
        if res is None or len(res)!=1:reason='result shape'
        if reason:report[name]=('skipped',reason);continue
        expect=res[0];expr=test.text.strip()
        # The catalog shares fixtures between suites. Preserve the suite's
        # logical URI for both the target's resource manifest and live oracle.
        refs=[m[2] for m in re.finditer(r"""(?<![\w:.-])(?:fn:)?(?:doc|doc-available|unparsed-text(?:-lines|-available)?|unparsed-binary|json-doc|csv-doc)\s*\(\s*(["'])([^"']+)\1""",expr)]
        if re.search(r'\bparse-xml(?:-fragment)?\s*\(',expr):
            # XML literals in one suite may reference DTDs in another.
            refs.extend(m[2] for m in re.finditer(r"""\bSYSTEM\s+(["'])([^"']+)\1""",expr))
        for href in refs:
            try:ref=urlsplit(href)
            except ValueError:continue
            if ref.scheme or ref.netloc or ref.query or ref.fragment:continue
            asset=(path.parent/unquote(ref.path)).resolve()
            if asset.is_relative_to(ROOT.resolve()) and asset.is_file():
                expose(asset);has_source=True

        alternatives=list(expect) if expect.tag==NS+'any-of' else [expect]
        codes=[x.get('code') for x in alternatives if x.tag==NS+'error']
        try: version,declarations,expr,declares_base=split_main_module(expr,work,timeout,bindings)
        except StaticSyntaxError as problem:
            matched=problem.code in codes or '*' in codes
            report[name]=('passed' if matched else 'failed',str(problem))
            continue
        except (ValueError,sp.TimeoutExpired) as problem:
            report[name]=('skipped',str(problem) if isinstance(problem,ValueError) else 'standalone syntax timed out')
            continue
        try:checks=[assertion(x,path.parent) for x in alternatives if x.tag!=NS+'error']
        except ValueError as err:report[name]=('skipped',str(err));continue
        check=' or '.join('('+part+')' for part in checks) if checks else None
        expr=environment(expr,bindings,context)
        if check:check=environment(check,bindings,context)
        prolog=''.join('declare namespace '+k+'='+xq(v)+';\n' for k,v in sorted(namespaces.items()))
        reads_resource=re.search(r'(?<![\w:.-])(?:fn:)?(?:doc|doc-available|parse-xml(?:-fragment)?|unparsed-text(?:-lines|-available)?|unparsed-binary|json-doc|csv-doc)\s*\(',test.text)
        if (has_source or reads_resource) and not declares_base:
            prolog='declare base-uri '+xq(path.as_uri())+';\n'+prolog
        prolog=version+'\n'+prolog+declarations+'\n' if version or declarations else prolog
        if check:identity_assertions[name]=(prolog,'let $result := ('+expr+') return boolean('+check+')')
        if assert_in_target:
            # Evaluate the published predicate on the live result in each artifact.
            # count() forces the subject even for an expected-error-only test.
            predicate='boolean('+check+')' if check else 'count($result) lt 0'
            expr='let $result := ('+expr+') return '+predicate
        else:
            expr='Q{urn:sxml:qt4:carrier}encode(('+expr+'))'
        if codes:
            errors[name]=codes
            handler='*' if '*' in codes else ' | '.join('err:'+code for code in codes)
            expr='try { '+expr+' } catch '+handler+' { '+('true()' if assert_in_target else '"expected-error"')+' }'
        cases[prolog].append((name,expr,check))
    manifest.write(work/'app.xml',encoding='utf-8')
    def batch(rows,prolog,direct=False):
        if not rows:return
        branch='false()' if assert_in_target else '()'
        for i,(_,expr,_) in reversed(list(enumerate(rows))):
            branch=f'if ($Q{{urn:sxml:qt4:carrier}}case eq {i}) then ({expr}) else '+branch
        prelude=CARRIER.splitlines()[0]+'\n' if assert_in_target else CARRIER
        (work/'test.xq').write_text(prolog+prelude+branch)
        out=work/'build'
        try:
            run_tool([COMPILER/compiler,work/'app.xml','--target',target,'--frontend','checked','--out',out],
                   check=True,capture_output=True,text=True,timeout=timeout)
            if target=='all':
                execute(['cc','-I',out,TEST/'native.c',out/'libapp.a','-o',out/'native'],timeout=timeout)
                command=['node',TEST/'targets.mjs',out,'--independent']
            else:
                command=javascript_command(out)
            run=run_tool(command,input=json.dumps(list(range(len(rows)))),
                       capture_output=True,text=True,check=True,timeout=timeout)
            values=json.loads(run.stdout)
        except (sp.CalledProcessError,sp.TimeoutExpired) as err:
            if len(rows)>1:
                mid=len(rows)//2;batch(rows[:mid],prolog,direct);batch(rows[mid:],prolog,direct);return
            name=rows[0][0]
            if isinstance(err,sp.TimeoutExpired):
                report[name]=('skipped',f'{Path(err.cmd[0]).name} exceeded the {timeout}s case budget')
                return
            detail=(err.stderr or str(err)).replace(str(work),'$WORK')
            codes=re.findall(r'(?<![A-Z0-9])(?:XPST|XQST|XPTY)\d{4}(?![A-Z0-9])',detail)
            # A static error cannot enter an XQuery catch clause. Accept it
            # only if the isolated compiler actually diagnosed the expected code.
            if not direct and codes and (set(errors.get(name,())) & set(codes) or '*' in errors.get(name,())):
                report[name]=('passed','static '+codes[0]);return
            issue=re.search(r'(Error: portable query error \d+|AssertionError[^\n]*|^.*?line \d+, column[^\n]*)',detail,re.M)
            report[name]=('failed',issue.group().strip() if issue else detail.strip().splitlines()[-1]);return
        def check_items(name,check,items):
            if direct:return ('passed','assertion on live XDM result') if items==['btrue'] else ('failed','assertion on live XDM result')
            if items==['expected-error'] and name in errors:ok=True
            elif check is None:ok=False
            elif '?' in items:return ('skipped','unrepresented result item')
            else:
                try:seq=reconstruct(items)
                except ValueError as err:return ('failed','invalid result carrier: '+str(err))
                oracle=work/'assert.xq';oracle.write_text(prolog+'let $result := ('+seq+') return boolean('+check+')')
                try:result=run_tool([SXML,'xquery','--method=text',oracle],capture_output=True,text=True,timeout=timeout)
                except sp.TimeoutExpired:return ('skipped','reference assertion exceeded the case budget')
                if result.returncode:return ('skipped','assertion unavailable in reference evaluator')
                ok=result.stdout.strip()=='true'
            return ('passed','') if ok else ('failed','catalog assertion')
        for (name,_,check),outputs in zip(rows,values,strict=True):
            if target=='js':outputs={'js':outputs}
            if assert_in_target:
                wrong=[backend for backend,value in outputs.items() if value is not True]
                report[name]=('failed',', '.join(wrong)+' catalog assertion') if wrong else ('passed','')
                continue
            checked={}
            for backend,items in outputs.items():
                key=tuple(items)
                if key not in checked:checked[key]=check_items(name,check,items)
                status,reason=checked[key]
                if status=='failed':report[name]=(status,backend+' '+reason);break
            else:
                report[name]=next((answer for answer in checked.values() if answer[0]=='skipped'),next(iter(checked.values())))

    for prolog,rows in cases.items():
        for start in range(0,len(rows),16):batch(rows[start:start+16],prolog)
    if assert_in_target:return
    # A value-only transport cannot preserve shared node identity or closures.
    # Run the published assertion on the live value in each compiled target and
    # independently evaluate the same expression and assertion in SXML.
    direct=defaultdict(list)
    for name,(prolog,query) in identity_assertions.items():
        if report.get(name)!=('skipped','unrepresented result item'):continue
        oracle=work/'assert-live.xq';oracle.write_text(prolog+query)
        try:reference=run_tool([SXML,'xquery','--method=text',oracle],capture_output=True,text=True,timeout=timeout)
        except sp.TimeoutExpired:
            report[name]=('skipped','live reference assertion exceeded the case budget');continue
        if reference.returncode or reference.stdout.strip()!='true':
            report[name]=('skipped','live assertion unavailable or unsuccessful in reference evaluator');continue
        direct[prolog].append((name,'Q{urn:sxml:qt4:carrier}encode(('+query+'))',None))
    for prolog,rows in direct.items():
        for start in range(0,len(rows),16):batch(rows[start:start+16],prolog,True)


def xml_report(reports,target,revision,timeout=None,assert_in_target=False,compiler='compile',assertion_mode=None):
    def counts(values):
        tally=Counter(values)
        return {key:str(tally[key]) for key in ('passed','failed','skipped')}
    overall=counts(status for suite in reports.values() for status,_ in suite.values())
    root=E.Element('conformance',revision=revision,targets=target,**overall)
    root.set('compiler',compiler)
    root.set('assertion', assertion_mode or ('in-target' if assert_in_target else 'value-carrier'))
    if target=='all':root.set('optimization',os.environ.get('SXML_APP_OPT_LEVEL','2'))
    if timeout is not None:root.set('timeout',str(timeout))
    for name,cases in sorted(reports.items()):
        suite=E.SubElement(root,'suite',name=name,**counts(status for status,_ in cases.values()))
        for case,(status,reason) in sorted(cases.items()):
            if status!='passed':E.SubElement(suite,status,case=case).text=reason
    E.indent(root)
    return E.tostring(root,encoding='unicode')+'\n'


def read_completed(path,revision,target,timeout,suites,case_names,assert_in_target=False,compiler='compile',assertion_mode=None):
    if not path or path.suffix!='.xml' or not revision or revision.endswith('-modified'):
        raise ValueError('--resume requires an XML report and a clean compiler checkout')
    if not path.exists():return {}
    previous=E.parse(path).getroot()
    budget=None if timeout is None else str(timeout)
    if (previous.tag!='conformance' or previous.get('revision')!=revision or
        previous.get('targets')!=target or previous.get('timeout')!=budget or previous.get('compiler')!=compiler or
        previous.get('assertion')!=(assertion_mode or ('in-target' if assert_in_target else 'value-carrier')) or
        target=='all' and previous.get('optimization','2')!=os.environ.get('SXML_APP_OPT_LEVEL','2')):
        raise ValueError('existing report uses a different revision, target, optimization level or case budget')
    reports={}
    for old in previous.findall('suite'):
        name=old.get('name')
        if name not in suites or name in reports:raise ValueError('unexpected or duplicate suite in existing report')
        cases=dict.fromkeys(case_names(name),('passed',''))
        for entry in old:
            key=entry.get('case')
            if entry.tag not in ('failed','skipped') or key not in cases or cases[key][0]!='passed':
                raise ValueError('invalid case in existing report')
            cases[key]=(entry.tag,entry.text or '')
        counts=Counter(status for status,_ in cases.values())
        if any(str(counts[k])!=old.get(k) for k in ('passed','failed','skipped')):
            raise ValueError('existing report has incomplete suite totals')
        reports[name]=cases
    return reports


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assert-in-target',action='store_true',help='return the published assertion as a boolean directly from each target')
    parser.add_argument('--compiler',choices=('compile','compile-reference'),default='compile')
    parser.add_argument('--resume',action='store_true',help='reuse completed suites in a matching revision-labelled XML report')
    parser.add_argument('--timeout',type=float,help='seconds per compiler, target or reference invocation; retry timed-out batches as smaller groups')
    parser.add_argument('--jobs',type=int,default=1,help='number of suites to run concurrently')
    parser.add_argument('--target',choices=('all','js'),default='all');parser.add_argument('suites',nargs='+');parser.add_argument('--report',type=Path);args=parser.parse_args()
    if args.timeout is not None and not args.timeout>0:parser.error('--timeout must be positive')
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    suites=[]
    for pattern in args.suites:
        paths=sorted(ROOT.glob(pattern+'.xml'))
        if not paths:parser.error('no QT4 suites matched '+pattern)
        suites.extend(str(p.relative_to(ROOT).with_suffix('')) for p in paths)

    def evaluate(suite):
        report={}
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp)
            (work/'app.xml').write_text('<application><interface entry="run"><function name="run" params="u32" result="seq:string"/></interface><query source="test.xq"/></application>')
            catalog=ROOT/(suite+'.xml')
            assets=catalog.with_suffix('')
            if assets.is_dir():
                # Catalog literals are relative to the suite. Give the
                # temporary application the same resources under those URIs.
                app=E.parse(work/'app.xml')
                for file in sorted(assets.rglob('*')):
                    if file.is_file():
                        for uri in (file.as_uri(),file.relative_to(catalog.parent).as_posix()):
                            E.SubElement(app.find('interface'),'resource',uri=uri,source=str(file))
                app.write(work/'app.xml',encoding='utf-8')
            run_set(catalog,work,report,args.target,args.timeout,args.assert_in_target,args.compiler)
        return suite,report

    reports={}
    revision=None
    if args.report and args.report.suffix=='.xml':
        revision=sp.check_output(['git','rev-parse','HEAD'],cwd=COMPILER,text=True).strip()
        dirty=sp.check_output(['git','status','--porcelain','--','.'],cwd=COMPILER,text=True)
        if dirty:revision+='-modified'
    if args.resume:
        def case_names(name):
            return (c.get('name') for c in E.parse(ROOT/(name+'.xml')).getroot().findall(NS+'test-case'))
        try:reports=read_completed(args.report,revision,args.target,args.timeout,suites,case_names,args.assert_in_target,args.compiler)
        except ValueError as exc:parser.error(str(exc))
    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        futures=[executor.submit(evaluate,suite) for suite in dict.fromkeys(suites) if suite not in reports]
        for future in as_completed(futures):
            suite,report=future.result()
            reports[suite]=report
            print(suite,dict(Counter(result[0] for result in report.values())),flush=True)
            if args.report:
                tmp=args.report.with_suffix(args.report.suffix+'.tmp')
                contents=xml_report(reports,args.target,revision,args.timeout,args.assert_in_target,args.compiler) if revision else json.dumps(reports,indent=2,sort_keys=True)+'\n'
                tmp.write_text(contents)
                tmp.replace(args.report)
    return int(any(status=='failed' for cases in reports.values() for status,_ in cases.values()))
if __name__=='__main__':raise SystemExit(main())
