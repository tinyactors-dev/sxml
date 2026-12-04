"""Compare runtime binary32/64 text and decimal casts with native SXML."""
import json
from pathlib import Path
import random
import struct
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

body = '''let $f:=xs:float($s),$d:=xs:double($s)
  return (string($f),string($d),
    try {string(xs:decimal($f))} catch err:FOCA0002 {"nonfinite"},
    try {string(xs:decimal($d))} catch err:FOCA0002 {"nonfinite"})'''
values = ['NaN','INF','-INF','-0','+0','0.1','-0.5','1E-6','1E6','1E-45','1E-38',
          '1E-324','5E-324','2.2250738585072014E-308','1.7976931348623157E308']
rng = random.Random(195)
for width, fields, mantissa, kind in [(32,255,23,'f'),(64,2047,52,'d')]:
    # Exercise every exponent and both neighbors of powers of two. Include
    # odd and even significands to check inclusive and exclusive midpoints.
    for field in range(fields):
        fractions = [rng.getrandbits(mantissa)]
        if field % 37 == 0 or field in (0,1,fields-1):
            fractions += [0,1,(1 << mantissa)-1]
        for fraction in fractions:
            bits = (rng.randrange(2) << (width-1)) | (field << mantissa) | fraction
            values.append(repr(struct.unpack('>'+kind,bits.to_bytes(width//8,'big'))[0]))

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" '
        'params="string" result="seq:string"/></interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('declare variable $s as xs:string external; '+body)
    make(app,app/'out')
    for i in range(0,len(values),96):
        batch = values[i:i+96]
        query = 'serialize(array{for $s in ('+','.join(map(json.dumps,batch))+') return array{'+body+'}},map{"method":"json"})'
        expected = json.loads(execute([SXML,'xquery','--method=text','--expression='+query]))
        for value,want,got in zip(batch,expected,targets(app/'out',batch),strict=True):
            assert got == want,(value,got,want)
    print(f'{len(values)} lexical and decimal renderings agreed with SXML on all three targets')
