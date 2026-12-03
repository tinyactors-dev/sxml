"""Check XML assertion transport, including distinctions hidden by default deep equality."""
from pathlib import Path
import tempfile
from xml.etree import ElementTree as E
from qt4 import NS,run_set
from catalog_xml import xml_tokens

with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    (work/'app.xml').write_text('<application><interface entry="run"><function name="run" params="u32" result="seq:string"/></interface><query source="test.xq"/></application>')
    fixture='<p:doc xmlns:p="urn:doc" a="A" p:b="B">a<![CDATA[b]]>&amp;<!--C--><?pi P?></p:doc>'
    (work/'expected.xml').write_text('<?xml version="1.0"?>'+fixture)
    query='(<p:doc xmlns:p="urn:doc" p:b="B" a="A">ab&amp;<!--C--><?pi P?></p:doc>)'
    tests=[('external',query,None,{'file':'expected.xml'}),
           ('fragment','(text {"start"},<a/>,<b/>,1,2)','start<a/><b/>1 2',{}),
           ('prefix',query,fixture.replace('p:','q:').replace(':p=',':q='),{'ignore-prefixes':'true'}),
           ('unused-namespace','<a xmlns:q="urn:q"><b/></a>', '<a xmlns:q="urn:q"><b/></a>',{}),
           ('empty','()','',{}),
           ('scalar','"a &amp; b"','a &amp; b',{})]
    root=E.Element(NS+'test-set')
    for name,code,expected,attrs in tests:
        case=E.SubElement(root,NS+'test-case',name=name);E.SubElement(case,NS+'test').text=code
        E.SubElement(E.SubElement(case,NS+'result'),NS+'assert-xml',attrs).text=expected
    path=work/'catalog.xml';E.ElementTree(root).write(path)
    report={};run_set(path,work,report,'all',90)
    assert all(report[name][0]=='passed' for name, *_ in tests),report
    for changed in (fixture.replace('C-->','D-->'),fixture.replace(' a="A"',' xmlns:extra="urn:extra" a="A"'),fixture.replace('pi P','pi Q'),
                    fixture.replace('p:','q:').replace(':p=',':q='),fixture.replace('ab','xx').replace('CDATA[b','CDATA[c')):
        assert xml_tokens(fixture.encode(),False)!=xml_tokens(changed.encode(),False)
    print(f'{len(report)} XML catalog assertions passed on C, JS and Wasm')
