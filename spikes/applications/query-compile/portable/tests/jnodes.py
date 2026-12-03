"""Compare runtime JTree construction, identity, selectors and coercion against SXML."""
from pathlib import Path
import tempfile
import json
from check import SXML, execute, targets, xq
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    body='''let $t := jtree(map{'title': $s, 'nums':[(), (1,2), 3]}),
                $members := $t/nums/*, $a := array:of-members($members)
            return (jvalue($t/title), array:size($t/nums),
              count($members), $members ! jkey(), $members ! count(jvalue(.)),
              $members[1]/.. is $members[3]/.., root($members[2]) is $t,
              $t/nums/2 is $members[2], deep-equal($a,[(),(1,2),3]),
              $members[2] instance of jnode(2,xs:integer+),
              $members[2] instance of jnode(1), $t instance of jnode(()),
              $members[2] instance of node(),$members[2] instance of xnode(),
              count($members[2]/following-sibling::*),count($members[2]/ancestor::*),
              string-join(data($members[2]) ! string(.),','), $t?title,
              jtree(fn($x){$x})($s),boolean($t),
              try {string($members[2])} catch err:XPTY0004 {'multi'},
              try {count($t/@*)} catch err:XPTY0004 {'axis'}) ! string(.)'''
    (app/'main.xq').write_text('declare variable $s as xs:string external; '+body)
    compile_all(app,app/'out')
    cases=['','αβ','title','𐐷']
    oracle=app/'oracle.xq'
    oracle.write_text('serialize(array{for $s in '+xq(cases)+'?* return array{'+body+'}},map{"method":"json"})')
    expected=json.loads(execute([SXML,'xquery','--method=text',oracle]))
    actual=targets(app/'out',cases)
    for wanted,got in zip(expected,actual,strict=True):
        assert got==wanted,(got,wanted)
    print('JNode identity, typed keys, ancestor/sibling axes, array coercion and lookup match SXML on three targets')
