"""Compile higher-order operator functions while their operands stay dynamic."""
from pathlib import Path
import tempfile
from check import targets
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="u32" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('''declare variable $n as xs:integer external;
        let $add := op('+'), $m := map:merge((map{'k': $n},map{'k': 1}),{'duplicates':$add})
        return ($m?k, array:fold-left([$n,2,3],0,$add), op('ne')($n,7),
                op('otherwise')((),$n),op('||')('x',$n),op(',')($n,()),
                function-arity($add), $add instance of fn(item()*,item()*) as item()*,
                try { function-arity(op('/')) } catch err:XPTY0004 { 'unknown' }) ! string(.)''')
    compile_all(app,app/'out')
    ns=[0,7,19,4294967295]
    assert targets(app/'out',ns)==[[str(n+1),str(n+5),str(n!=7).lower(),str(n),
                                    'x'+str(n),str(n),'2','true','unknown'] for n in ns]
    print('Operator closures, runtime operands, subtype tests and duplicate-key callbacks agree across three targets')
