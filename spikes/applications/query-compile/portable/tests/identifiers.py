"""ID lookup on runtime documents and on a packaged DTD with typed attributes."""
from pathlib import Path
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as E
from check import COMPILER, make, targets
from coverage import BIND, compare

with TemporaryDirectory() as tmp:
    work=Path(tmp)
    query=BIND+'''
    let $doc := document{<r>{for $w at $p in $s?* return <v xml:id="{$w}" i="{$p}"/>}</r>}
    return (id(('end  a','a','not:name','猫'),$doc) ! string(@i),
            element-with-id('a end',$doc/r/v[1]) ! string(@i),
            try {count(id((),<bare/>))} catch * {local-name-from-QName($err:code)}) ! string(.)'''
    compare(work,'identifiers',query,[['a','猫','a','end'],['end','猫'],['x','a','y','a']])
    app=work/'input';app.mkdir()
    manifest=E.parse(COMPILER/'portable/tree.xml')
    E.SubElement(manifest.find('.//record'),'field',name='idFlags',type='u32')
    manifest.find('query').set('source','input.xq')
    manifest.write(app/'app.xml')
    (app/'input.xq').write_text('''declare variable $d as document-node() external;
      for $root in ($d,document{$d/*}) return (
        string-join(id('a b',$root)!name(),','),
        string-join(element-with-id('a b',$root)!name(),','),
        string-join(idref(('b','a'),$root)!name(),','),
        string(count(idref('a b',$root))),
        string(count(in-scope-prefixes($root/*))))''')
    def row(kind,parent,last,name='',value='',marks=0):
        return dict(kind=kind,parent=parent,last=last,name=name,uri='',value=value,idFlags=marks)
    tape=[row(0,0,7,value='ab'),row(1,1,7,'r','ab'),row(2,2,3,'refs','a b',2),
          row(1,2,5,'v','a',1),row(3,4,5,value='a'),row(1,2,7,'w','b'),row(2,6,7,'i','b',1)]
    make(app,app/'out','checked')
    # Namespace-preserving copying may synthesize the xml namespace for a
    # host tape without namespace rows. ID selection is independent of it.
    result=targets(app/'out',[tape])[0]
    assert result[:4]==result[5:9]==['v,w','r,w','refs','0'],result
    compare(work,'inline-dtd',BIND+'''let $d:=parse-xml('<!DOCTYPE r [<!ELEMENT r ANY><!ELEMENT x EMPTY><!ATTLIST x a ID #IMPLIED b IDREF #IMPLIED>]><r><x a="v" b="v"/></r>')
        return (id($s?1,$d),idref($s?1,$d)) ! name(.)''',[['v'],['unknown']])
    packaged=work/'packaged';packaged.mkdir()
    (packaged/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/><resource uri="urn:example:d" source="d.xml"/></interface><query source="d.xq"/></application>')
    (packaged/'d.xml').write_text('<!DOCTYPE r [<!ELEMENT r ANY><!ELEMENT n EMPTY><!ATTLIST n id ID #IMPLIED refs IDREFS #IMPLIED>]><r><n id="a"/><n id="b" refs="a b"/></r>')
    (packaged/'d.xq').write_text('''declare variable $s external; let $d:=doc('urn:example:d')
      return (string-join(id($s,$d)/@id,','),string-join(idref($s,$d)/../@id,','))''')
    make(packaged,packaged/'out','checked')
    assert targets(packaged/'out',['a','b a','missing'])==[['a','b'],['a,b',''],['','']]
    print('Document ordering, duplicate IDs, typed ID/IDREF flags, copies and a packaged DTD passed on C, JS and Wasm')
