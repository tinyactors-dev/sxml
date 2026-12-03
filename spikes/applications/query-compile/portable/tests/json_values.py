"""Use independent expectations for the default JSON parser with runtime text."""
from pathlib import Path
import json
import tempfile
from check import SXML, execute, targets, xq
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('''declare variable $s as xs:string external;
        declare function local:tokens($v) {
            typeswitch($v) case empty-sequence() return "null"
            case map(*) return ("{",for $k in sort(map:keys($v)) return ($k,local:tokens($v($k))),"}")
            case array(*) return ("[",for $i in 1 to array:size($v) return local:tokens($v($i)),"]")
            default return string($v) };
        try { local:tokens(parse-json($s)) } catch err:FOJS0001 { "invalid" }''')
    compile_all(app,app/'out')
    valid=[('null',['null']), (' true\n',['true']), ('\ufefffalse',['false']), (' -0 ',['-0']),
           ('1e400',['INF']),('-1.25e+2',['-125']),('""',['']), ('{}',['{','}']),('[]',['[',']']),
           (r'"\uD841\uDF0E\u0000\uD800x\uDC00"',['𠜎\ufffd\ufffdx\ufffd']),
           (r'"\b\f\n\r\t\/\\"',['\b\f\n\r\t/\\']),
           ('{"a":1,"a":2,"q":[null,{},[],{"v":"猫"}]}',['{','a','1','q','[','null','{','}','[',']','{','v','猫','}',']','}'])]
    invalid=['',' ','nul','01','-','+.9','4.','1e+','"unclosed','"\n"',r'"\v"',r'"\u0G00"',
             '[1,]','[}','{"a":}','{"a":0,}', '{}[]',' [false true]','[]\ufeff']
    inputs=[v for v,_ in valid]+invalid
    declarations,expression=(app/'main.xq').read_text().split('external;',1)[1].split('};',1)
    oracle=app/'oracle.xq'
    oracle.write_text(declarations+'}; serialize(array{for $s in '+xq(inputs)+'?* return array{'+expression+'}},{"method":"json"})')
    actual=targets(app/'out',inputs)
    assert actual==json.loads(execute([SXML,'xquery','--method=text',oracle]))
    for s,wanted,got in zip(inputs,[r for _,r in valid]+[['invalid']]*len(invalid),actual,strict=True):
        assert got==wanted,(s,got,wanted)
    print(f'{len(inputs)} runtime JSON cases agree on C, JS and Wasm, including duplicate keys, escapes, numbers and malformed inputs')
