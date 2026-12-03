"""Cross-check runtime binary casts and map keys against Python's octet codecs."""
import base64
import random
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
        if ($s castable as xs:base64Binary) then
          let $b := xs:base64Binary($s), $hex := xs:hexBinary($b)
          return (string($b),string($hex),string(map{$hex : 1}($b)),
                  string(deep-equal([$hex,()],[$b,()])))
        else try { string(xs:base64Binary($s)) } catch err:FORG0001 { "invalid" }''')
    compile_all(app,app/'out')
    rng=random.Random(310)
    inputs=[];expected=[]
    for n in [0,1,2,3,4,5,11,32,63,64,65,191,256]:
        raw=rng.randbytes(n)
        canonical=base64.b64encode(raw).decode()
        inputs.append(' \n'+'\t'.join(canonical)+'\r ')
        expected.append([canonical,raw.hex().upper(),'1','true'])
    for invalid in ['A','QQ','QQ=','Q===','====','QQ==A','AB==','AAB=','-/8=','💡']:
        inputs.append(invalid);expected.append(['invalid'])
    assert targets(app/'out',inputs)==expected
    print(f'{len(inputs)} runtime binary lexical, same-key and deep equality cases on C, JS and Wasm')
