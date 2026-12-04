"""Check built-in node tests for newly parsed, constructed, and copied trees."""
from pathlib import Path
from tempfile import TemporaryDirectory
from coverage import BIND,compare
from check import make,targets

with TemporaryDirectory() as tmp:
    work=Path(tmp)
    for mode in ('preserve','strip'):
        for namespaces in (False,True):
            scope='count(in-scope-prefixes($e)) ge 1,' if namespaces else ''
            compare(work,mode+('-ns' if namespaces else ''),'declare construction '+mode+';'+BIND+'''
              let $p:=parse-xml('<r a="x"><v/></r>'),
                  $fresh:=element root {attribute a {$s?1},<v/>},
                  $d:=document {element wrapper {$p/*,$fresh}}
              return (for $e in ($p/*,$fresh,$d/*,$d/*/*,$d/*/*/v) return (
                  '''+scope+'''
                  $e instance of element(*,xs:anyType),$e instance of element(*,xs:untyped),
                  $e instance of element(*,xs:anySimpleType),
                  exists($e/self::element(*,xs:untyped)),
                  every $a in $e/@* satisfies $a instance of attribute(*,xs:untypedAtomic),
                  exists($e/@* intersect $e/attribute::attribute(*,xs:string))
              ),$d instance of document-node(element(wrapper,xs:untyped))) ! string(.)''',[['input']])
    app=work/'modules';app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><query source="main.xq"/></application>')
    (app/'module.xqm').write_text('''module namespace m="urn:m"; declare construction preserve;
      declare function m:element($s){element original {attribute id {$s}}};''')
    (app/'main.xq').write_text('''import module namespace m="urn:m" at "module.xqm";
      declare construction strip; declare variable $s external;
      let $a:=m:element($s), $b:=document {$a}
      return ($a instance of element(*,xs:untyped), $b/* instance of element(*,xs:untyped),
              $b/*/@id instance of attribute(*,xs:untypedAtomic), $b/*/@id = $s) ! string(.)''')
    make(app,app/'out','checked')
    assert targets(app/'out',['x','y'])==[['false','true','true','true']]*2
    print('A stripping module removed an imported element annotation on all three targets')
