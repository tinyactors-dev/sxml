"""Exercise resize, collisions, key-family fallback and persistent input maps."""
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
        let $pairs := for $k in 1 to $n return map:entry($k,$k),
            $base := map:merge(($pairs,map{'Aa':10},map{'BB':20})),
            $merged := map:merge(($base,map{xs:double(1):42},map{xs:NCName('Aa'):30},
                           map{xs:float('NaN'):8},map{xs:double('NaN'):9}),{'duplicates':'use-last'})
        return (map:size($base),map:size($merged),$base(1),$merged(1),$base?Aa,$merged?Aa,
                $merged?BB,$merged(xs:float('NaN')),$base($n)) ! string(.)''')
    compile_all(app,app/'out')
    counts=[1,7,8,15,16,17,64,129,1600]
    expected=[[str(v) for v in (n+2,n+3,1,42,10,30,20,9,n)] for n in counts]
    assert targets(app/'out',counts)==expected
    print('Map insertion, growth, hash collisions, NaNs, mixed keys and persistent originals agree on three targets')
