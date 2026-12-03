"""Select bundled resources by runtime URI after removing every build-time asset."""
from pathlib import Path
import tempfile
from check import make,targets

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    (root/'app.xml').write_text('''<application><interface entry="run">
      <resource uri="https://example.test/data/a.csv" source="a.csv"/>
      <resource uri="https://example.test/data/bad" source="bad"/>
      <function name="run" params="string" result="seq:string"/></interface><query source="run.xq"/></application>''')
    (root/'a.csv').write_bytes(b'h,b\nx,y\n')
    (root/'bad').write_bytes(b'\xff\xfe\xff')
    (root/'library.xqm').write_text('''module namespace r="urn:reader";
        declare base-uri "https://example.test/data/";
        declare function r:reader(){csv-doc#2};
        declare function r:lines(){unparsed-text-lines#1};
        declare function r:available(){function-lookup(xs:QName('fn:unparsed-text-available'),1)};''')
    (root/'run.xq').write_text('''declare base-uri "https://example.test/elsewhere/";
        import module namespace r="urn:reader" at "'''+(root/'library.xqm').as_uri()+'''";
        declare variable $href as xs:string external;
        (r:available()($href),unparsed-text-available($href),
         try {r:reader()($href,{'header':true()})?get(1,'b')} catch * {local-name-from-QName($err:code)},
         try {r:lines()($href)} catch * {local-name-from-QName($err:code)},
         try {unparsed-binary(resolve-uri($href,'https://example.test/data/'))} catch * {local-name-from-QName($err:code)}
        ) ! string(.)''')
    out=root/'out';make(root,out,'checked')
    for file in ('a.csv','bad'):(root/file).unlink()
    ok=['true','false','y','h,b','x,y','aCxiCngseQo=']
    missing=['false','false','FOUT1170','FOUT1170','FOUT1170']
    actual=targets(out,['a.csv','./a.csv','../data/a.csv','https://example.test/data/a.csv','missing','bad'])
    both=[ok[0],'true',*ok[2:]]
    assert actual==[ok,ok,both,both,missing,['false','false','FOUT1200','FOUT1200','//7/']],actual
    print('Runtime URI selection, captured module bases, byte decoding and missing resources matched on C, JS and Wasm')
