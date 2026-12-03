"""RFC 3986 references preserve component boundaries and the lexical base of function items."""
from pathlib import Path
import tempfile
from coverage import BIND,compare
from check import make,targets

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    base='http://a/b/c/d;p?q'
    hrefs=['g','./g','g/','/g','//g','?y','g?y','#s','g#s','g?y#s',';x','','.','./','..','../',
           '../g','../..','../../g','../../../g','/./g','/../g','g.','..g','./g/.','g/../h','g?y/../x',
           'g#s/./x','?#','//','//x/../','猫/%2f','http://A/a/../b','http://host/%xz','1bad:foo','#a#b','x  y']
    inputs=[[x,base] for x in hrefs]+[['h','relative'],['h','bad:%zz'],['a:b','bad base'],['h',''],['#','file:///x?']]
    compare(app,'references',BIND+"""
        let $resolve:=resolve-uri#2
        return try {let $u:=$resolve($s?1,$s?2) return (string($u),type-of($u),count(resolve-uri((),$s?2))!string(.))}
               catch * {local-name-from-QName($err:code)}""",inputs)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><query source="main.xq"/></application>')
    lib=app/'library.xqm'
    lib.write_text('''module namespace m="urn:m"; declare base-uri "https://lib.example/manual/";
      declare function m:resolve(){resolve-uri#1};''')
    (app/'main.xq').write_text('''declare base-uri "https://main.example/book/";
      import module namespace m="urn:m" at "'''+lib.as_uri()+'''";
      declare variable $x as xs:string external;
      let $f := m:resolve(), $g:=function-lookup(xs:QName('fn:resolve-uri'),2)
      return (resolve-uri($x), $f($x), $g($x,())) ! string(.)''')
    make(app,app/'out','checked')
    assert targets(app/'out',['x','../p'])==[
        ['https://main.example/book/x','https://lib.example/manual/x','https://main.example/book/x'],
        ['https://main.example/p','https://lib.example/p','https://main.example/p']]
    print('Direct calls, named functions and function-lookup used the static base URI of the defining module')
