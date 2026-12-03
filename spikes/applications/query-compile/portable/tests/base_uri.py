"""Check XML Base after construction, reparenting, parsing and resource lookup."""
from pathlib import Path
import tempfile
from coverage import BIND,compare
from check import make, targets

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    compare(root,'node-base','declare base-uri "https://example.test/docs/input.xml";'+BIND+"""
        let $rel := $s?1, $nested := $s?2, $get:=base-uri#1,
            $e:=<r xml:base="{$rel}"><child xml:base="{$nested}" a="v">x<!--c--><?t p?></child></r>,
            $copy:=<copy xml:base="https://else.test/a/">{$e/child}</copy>,
            $parse:=parse-xml('<a xml:base="../from-parse/"/>')
        return ($get($e), $e/child/(@a,node()) ! base-uri(.), $copy/child/@a ! base-uri(.),
            type-of($get($e)), count(base-uri(namespace p {'urn:p'})), count(base-uri(attribute a{'x'})),
            base-uri(document{$e}),base-uri($parse),base-uri($parse/*), base-uri(csv-to-xml($rel)),
            base-uri(json-to-xml('{"a":0}')),count(base-uri(text{'s'}))) ! string(.)""",
        [['chapters/','one'],['',''],['../','../base'],['https://cdn.test/root','?query']])
    lib=root/'module.xqm'
    lib.write_text('''module namespace m="urn:unit"; declare base-uri "https://lib.test/b/";
        declare function m:root($v) {<a xml:base="{$v}"/>};''')
    (root/'app.xml').write_text('''<application><interface entry="run">
        <resource uri="https://resources.test/a/book.xml" source="book.xml"/>
        <function name="run" params="string" result="seq:string"/></interface><query source="run.xq"/></application>''')
    (root/'book.xml').write_text('<b xml:base="../assets/"><img/></b>')
    (root/'run.xq').write_text('declare base-uri "https://main.test/a/"; import module namespace m="urn:unit" at "'+
        lib.as_uri()+'''"; declare variable $v as xs:string external;
        let $n:=m:root($v),$copy:=<wrapper>{$n}</wrapper>,$doc:=doc('https://resources.test/a/book.xml')
        return ($n,$copy/*,$doc,$doc//img) ! string(base-uri(.))''')
    make(root,root/'out','checked')
    assert targets(root/'out',['more/'])==[['https://lib.test/b/more/','https://main.test/a/more/',
                                            'https://resources.test/a/book.xml','https://resources.test/assets/']]
    print('Imported constructors, subtree copies and packaged XML retained their logical base URIs')
