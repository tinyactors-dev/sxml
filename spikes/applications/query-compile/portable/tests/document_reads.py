"""Run closed document selection after removing every XML and DTD input."""
from pathlib import Path
from tempfile import TemporaryDirectory
from check import make, targets

with TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('''<application><interface entry="read">
      <function name="read" params="string" result="seq:string"/>
      <resource uri="https://site.test/data/book.xml" source="book.xml"/>
      <resource uri="https://site.test/data/ids.dtd" source="ids.dtd"/>
      </interface><query source="main.xq"/></application>''')
    (app/'ids.dtd').write_text('<!ELEMENT r (n*)><!ELEMENT n EMPTY><!ATTLIST n id ID #IMPLIED>')
    (app/'book.xml').write_text('<!DOCTYPE r SYSTEM "ids.dtd"><r> <n id="found"/> </r>')
    (app/'local.xml').write_text('<local/>')
    (app/'module.xqm').write_text('''module namespace m="urn:read";
      declare base-uri "https://site.test/data/";
      declare function m:available(){ doc-available#1 };
      declare function m:read($uri) {
        let $d:=doc($uri,{'trust-external':true(),'dtd-validation':true()})
        return (id('found',$d)!name(), string(document-uri($d)),
           string($d is doc($uri,{'dtd-validation':true(),'trust-external':true(),'stable':true()})),
           string(count(doc($uri,{'trust-external':true(),'strip-space':'all'})//text())))
      };''')
    (app/'main.xq').write_text('''import module namespace m="urn:read" at "module.xqm";
      declare variable $s as xs:string external;
      let $f:=doc#1, $find:=m:available()
      return (string($find($s)), string(doc-available($s)),
          if ($s='local.xml') then (name($f($s)/*),string($f($s) is doc('./local.xml')))
          else try {m:read($s)} catch * {local-name-from-QName($err:code)})''')
    make(app,app/'out','checked')
    for src in [*app.glob('*.xml'),app/'ids.dtd']:src.unlink()
    actual=targets(app/'out',['book.xml','local.xml','unknown','1:bad'])
    assert actual==[['false','false','n','https://site.test/data/book.xml','true','0'],
                    ['false','true','local','true'],['false','false','FODC0002'],
                    ['false','false','FODC0005']],actual
    print('Lexical URI resolution, indirect calls, diagnostic codes, external DTD IDs, whitespace and stable document identity passed on C, JS and Wasm')
