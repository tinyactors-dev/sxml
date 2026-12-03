"""Check the nine XSD string restrictions against SXML on dynamic Unicode data."""
import json
from pathlib import Path
import tempfile
from check import SXML, execute, targets, xq
from checked import compile_all

types=('normalizedString','token','language','NMTOKEN','Name','NCName','ID','IDREF','ENTITY')
with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    probes=[f'''if ($s castable as xs:{t}) then
        let $v:=xs:{t}($s) return (string($v),
            string($v instance of xs:{t}),string($v instance of xs:NCName),
            string(map{{$v : "present"}}(string($v))))
        else try {{ string(xs:{t}($s)) }} catch err:FORG0001 {{ "invalid" }}''' for t in types]
    probes.extend(['string(local-name-from-QName(xs:QName("map:get")) instance of xs:NCName)',
                   'string(prefix-from-QName(xs:QName("map:get")) instance of xs:NCName)',
                   'string(count(prefix-from-QName(QName("","local"))))'])
    body='('+','.join(probes)+')'
    (app/'main.xq').write_text('declare variable $s as xs:string external; '+body)
    compile_all(app,app/'out')
    cases=['',' ','a','1','_id','ab-1234','xx-','-xx','x--r','8-en','abcdefgh-12345678',
           'abcdefghi','a-abcdefghi',' a\t  b\n','a:b','a:b:c','É','名','𐐷9','\u0301x','x\u0301',' x\xa0y ']
    oracle=app/'oracle.xq'
    oracle.write_text('serialize(array{for $s in '+xq(cases)+'?* return array{'+body+'}},map{"method":"json"})')
    expected=json.loads(execute([SXML,'xquery','--method=text',oracle]))
    actual=targets(app/'out',cases)
    for s,observed,wanted in zip(cases,actual,expected,strict=True):
        assert observed==wanted,(s,observed,wanted)
    print(f'{len(cases)} runtime inputs across nine XSD string subtypes, map keys and QName accessors on three targets')
