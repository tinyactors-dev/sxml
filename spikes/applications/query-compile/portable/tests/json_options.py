"""Exercise JSON options supplied at runtime against the independent SXML evaluator."""
import json
from pathlib import Path
import tempfile
from check import SXML, execute, targets, xq
from checked import compile_all

body=r'''let $o := switch ($mode)
    case 'null' return {'null': [77]}
    case 'fallback' return {'fallback': fn($s){ concat('[',$s,']') }}
    case 'invalid-result' return {'fallback': fn($s){ () }}
    case 'escape' return {'escape':true()}
    case 'conflict' return {'escape':true(),'fallback':lower-case#1}
    case 'extension' return {QName('urn:app','testing'):true()}
    case 'unknown' return {'unexpected':12}
    case 'wrong' return {'liberal':'true'}
    case 'coerce' return {xs:anyURI('escape'):xs:untypedAtomic('true')}
    case 'adaptive' return {'number-format':$mode}
    case 'decimal' return {'number-format':$mode}
    default return {'duplicates':$mode}
return try {
   let $v := parse-json($s,$o)
   for $x in (if ($v instance of map(*)) then map:keys($v) ! (.,$v(.))
              else if ($v instance of array(*)) then $v?* else $v)
   return typeswitch ($x)
     case xs:integer return 'integer=' || $x
     case xs:decimal return 'decimal=' || $x
     case xs:double return 'double=' || $x
     case array(*) return 'array=' || string($x?1)
     default return string($x)
} catch err:XPTY0004 {'XPTY0004'} catch err:FOJS0005 {'FOJS0005'}
  catch err:FOJS0003 {'FOJS0003'} catch err:FOCA0002 {'FOCA0002'}'''

cases=[
    (mode,'{"k":1,"k":-2}') for mode in ('use-first','use-last','reject','other')
]+[(mode,'[-0,1.00100,98765432109876543210123456.0,12e+1,-1.2e-2,0.0000]')
   for mode in ('adaptive','decimal','use-first')]+[
    ('decimal','1e400'),('adaptive','1e400'),('null','[null,null]'),
    ('escape',r'["\u0000","\u0009","\u00Af","\uD801\uDC05","\uD800x","\u009F","\n","\\"]'),
    ('fallback',r'["\u0000","A\udAb0b","\uD800\u0000","\uD801\uDC05"]'),
    ('invalid-result',r'"\u0000"'),('conflict','null'),('extension','1'),
    ('unknown','0'),('wrong','false'),('coerce',r'{"\u0000":"\b"}'),
]
with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<record name="Input"><field name="mode" type="string"/><field name="s" type="string"/></record>'
        '<function name="run" params="Input" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('declare variable $s as xs:string external; '
                               'declare variable $mode as xs:string external; '+body)
    compile_all(app,app/'out')
    inputs=[dict(mode=mode,s=s) for mode,s in cases]
    oracle=app/'oracle.xq'
    oracle.write_text('serialize(array{for $v in '+xq(inputs)+'?* '
        'let $s := $v?s, $mode := $v?mode return array{'+body+'}},{"method":"json"})')
    expected=json.loads(execute([SXML,'xquery','--method=text',oracle]))
    actual=targets(app/'out',inputs)
    for case,want,got in zip(cases,expected,actual,strict=True):
        assert got==want,(case,want,got)
    print(f'{len(cases)} runtime JSON option combinations agree with SXML on native C, JS and Wasm')
