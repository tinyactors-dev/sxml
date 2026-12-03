"""Names of reachable declarations, native functions, anonymous closures and constructors."""
from pathlib import Path
import tempfile
from check import targets
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('''declare variable $s as xs:string external;
        declare function local:identity($v) { $v };
        let $ctor := xs:integer#1,
            $func := if ($s = "007") then local:identity#1 else fn:abs#1
        return (string($ctor($s)),string(function-name($func)),
                string(namespace-uri-from-QName(function-name($func))),
                string(function-name($ctor)),string(function-name(map:get#2)),
                string(count(([],map{},fn($n){$n},op('+')) ! function-name(.))),
                string(map{function-name(abs#1): $s}(xs:QName('fn:abs'))))''')
    compile_all(app,app/'out')
    fn='http://www.w3.org/2005/xpath-functions'
    expected=[['7','identity','http://www.w3.org/2005/xquery-local-functions','xs:integer','map:get','0','007'],
              ['9','fn:abs',fn,'xs:integer','map:get','0','9']]
    assert targets(app/'out',['007','9'])==expected
    print('Runtime function names, namespaces, constructor invocation and QName map keys agree on C, JS and Wasm')
