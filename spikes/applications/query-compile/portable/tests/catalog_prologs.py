"""Exercise independent prologs, UTF-8 offsets, and carrier name isolation in the W3C driver."""
import tempfile
from pathlib import Path
from xml.etree import ElementTree as E
from qt4 import NS, run_set

queries={
    'function': ('declare function local:encode($x) {$x || ";猫"}; local:encode("v")','"v;猫"'),
    'variable': ('declare variable $case := <q>π;猫</q>; string($case)','"π;猫"'),
    'version': ('xquery version "4.0"; declare namespace d="urn:case"; declare function d:f(){(: ; :) 7}; d:f()','7'),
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
    catalog=work/'catalog-test.xml'
    E.ElementTree(cases).write(catalog)
    report={}
    run_set(catalog,work,report,'js',90)
    assert all(report[name][0]=='passed' for name in queries),report
    print(f'{len(report)} independent catalog queries passed with their original prologs')
