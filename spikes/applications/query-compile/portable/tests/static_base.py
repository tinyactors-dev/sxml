"""Static base URI is captured by direct calls and named function items in each module."""
from pathlib import Path
import tempfile
from check import make,targets

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="bool" result="seq:string"/></interface><query source="main.xq"/></application>')
    library=app/'lib.xqm'
    library.write_text('''module namespace m="urn:library";
      declare base-uri "https://example.com/lib/";
      declare function m:base(){static-base-uri()};
      declare function m:reference(){static-base-uri#0};''')
    (app/'main.xq').write_text('''declare base-uri "https://example.com/main/";
      import module namespace m="urn:library" at "'''+library.as_uri()+'''";
      declare variable $use-lib external;
      let $read := if ($use-lib) then m:reference() else static-base-uri#0,
          $local := function-lookup(xs:QName('fn:static-base-uri'),0)
      return (static-base-uri(),m:base(),$read(),$local(),$read() instance of xs:anyURI) ! string(.)''')
    make(app,app/'out','checked')
    main,lib='https://example.com/main/','https://example.com/lib/'
    assert targets(app/'out',[False,True])==[[main,lib,main,main,'true'],[main,lib,lib,main,'true']]
    print('Direct calls, escaping references and lookup retained their module base URI on C, JS and Wasm')
