"""Exercise independent prologs, UTF-8 offsets, and carrier name isolation in the W3C driver."""
import tempfile
from pathlib import Path
from xml.etree import ElementTree as E
from qt4 import NS, run_set

queries={
    'function': ('declare function local:encode($x) {$x || ";猫"}; local:encode("v")','"v;猫"'),
    'variable': ('declare variable $case := <q>π;猫</q>; string($case)','"π;猫"'),
    'shadow': ('declare record string(x); string(2)?x','2'),
    'record': ('declare record local:R(x); local:R(42) instance of local:R','true()'),
    'item-type': ('declare type local:T as (xs:integer | xs:string); 42 instance of local:T','true()'),
    'version': ('xquery version "4.0"; declare namespace d="urn:case"; declare function d:f(){(: ; :) 7}; d:f()','7'),
    'boundary': ('declare boundary-space preserve; string(<e>   <a/>   </e>)', '"      "'),
    'empty-order': ('declare default order empty greatest; (for $i in (1,2) order by (if ($i eq 1) then () else $i) return $i)[1]', '2'),
    'unused-external': ('declare variable $x external; 42','42'),
    'default-external': ('declare variable $x as xs:integer external := 41; $x+1','42'),
    'unbound-external': ('declare variable $x external; try {$x} catch err:XPDY0002 {17}','17'),
    'literal': ('"declare variable $case"', '"declare variable $case"'),
}
with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    (work/'app.xml').write_text('<application><interface entry="run"><function name="run" params="u32" result="seq:string"/></interface><query source="test.xq"/></application>')
    cases=E.Element(NS+'test-set')
    for name,(code,expected) in queries.items():
        case=E.SubElement(cases,NS+'test-case',name=name)
        E.SubElement(case,NS+'test').text=code
        E.SubElement(E.SubElement(case,NS+'result'),NS+'assert-eq').text=expected
    case=E.SubElement(cases,NS+'test-case',name='live-record')
    E.SubElement(case,NS+'test').text='declare record local:R(x); local:R(3)'
    E.SubElement(E.SubElement(case,NS+'result'),NS+'assert-type').text='local:R'
    for name,expected in (('malformed-expected','XPST0003'),('malformed-other','XPST0008')):
        case=E.SubElement(cases,NS+'test-case',name=name)
        E.SubElement(case,NS+'test').text='declare(::)construction(::)Preserve; 1'
        E.SubElement(E.SubElement(case,NS+'result'),NS+'error',code=expected)
    catalog=work/'catalog-test.xml'
    E.ElementTree(cases).write(catalog)
    report={}
    run_set(catalog,work,report,'js',90)
    assert all(report[name][0]=='passed' for name in queries),report
    assert report['live-record'][0]=='passed',report
    assert report['malformed-expected'][0]=='passed' and report['malformed-other'][0]=='failed',report
    print(f'{len(report)} catalog prolog outcomes matched their expectations')
