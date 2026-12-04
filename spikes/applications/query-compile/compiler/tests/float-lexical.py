"""Check dynamic decimal-to-IEEE casts at ULP boundaries and against SXML."""
from decimal import Decimal, localcontext
import json
import math
from pathlib import Path
import random
import struct
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets, xq

def parts(value):
    if math.isnan(value): return [0, 3]
    if math.isinf(value): return [0, 2 if value > 0 else -2]
    if value == 0: return [0, -1 if math.copysign(1,value) < 0 else 1]
    return [value, 0]

def observers():
    return """declare function local:parts($v as xs:double) as xs:double* {
      if (is-NaN($v)) then (0e0,3e0)
      else if ($v eq xs:double('INF')) then (0e0,2e0)
      else if ($v eq xs:double('-INF')) then (0e0,-2e0)
      else if ($v eq 0e0) then (0e0,if (1e0 div $v lt 0e0) then -1e0 else 1e0)
      else ($v,0e0) };"""

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" '
        'params="string" result="seq:f64"/></interface><query source="main.xq"/></application>')
    body = """if ($s castable as xs:double) then
      (local:parts($s cast as xs:double),local:parts(xs:float($s)),local:parts(number($s)))
      else local:parts(number($s))"""
    (app/'main.xq').write_text('declare variable $s as xs:string external; ' + observers() + body)
    make(app, app/'out')
    cases = ['', ' ', '+', '-', '.', '1e', '.e0', '12 3', '0xA', '１２', 'Infinity', '+NaN',
             'NaN', 'INF', '-INF', '+INF', ' -0.000e+234 ', '--0', '1e'+'9'*60,
             '-1e-'+'9'*60, '-0e'+'9'*60, '.5', '18.', '\t-1.25E+3\n',
             '0.'+'0'*1400+'25e1402', '250'+'0'*1300+'e-1300']
    rng = random.Random(472)
    for _ in range(180):
        digits = str(rng.randrange(1,10**rng.randint(1,90)))
        point = rng.randrange(len(digits)+1)
        cases.append(rng.choice(['','-']) + digits[:point]+'.'+digits[point:]+'e'+str(rng.randint(-420,320)))
    # These rows also test the SXML lexical grammar and fn:number on invalid input.
    for start in range(0,len(cases),32):
        batch = cases[start:start+32]
        oracle = observers() + 'serialize(array{for $s in ' + xq(batch) + '?* return array{' + body + '}},map{"method":"json"})'
        expected = json.loads(execute([SXML,'xquery','--method=text','--expression='+oracle]))
        actual = targets(app/'out',batch)
        for text, row, want in zip(batch,actual,expected,strict=True):
            assert list(map(float,row)) == list(map(float,want)), (text,row,want)
    # Compare hard midpoints to their IEEE neighbors independently. The
    # perturbation may start beyond the parser's retained 800 significant digits.
    count = 0
    with localcontext() as ctx:
        ctx.prec = 2400
        for width,fmt,patterns in [(32,'>f',[0,1,0x007fffff,0x3f800000,0x3f800001,0x7f7ffffe]),
                                   (64,'>d',[0,1,0xfffffffffffff,0x3ff0000000000000,
                                             0x3ff0000000000001,0x7feffffffffffffe])]:
            rows, expected = [], []
            for bits in patterns:
                a,b = [struct.unpack(fmt, i.to_bytes(width//8,'big'))[0] for i in (bits,bits+1)]
                middle = (Decimal.from_float(a)+Decimal.from_float(b))/2
                epsilon = Decimal(1).scaleb(middle.adjusted()-1000)
                for sign in [1,-1]:
                    for exact, nearest in [(middle-epsilon,a),(middle,b if bits%2 else a),(middle+epsilon,b)]:
                        rows.append(format(sign*exact,'f'))
                        expected.append(parts(sign*nearest))
            for text, want, actual in zip(rows,expected,targets(app/'out',rows),strict=True):
                begin = 0 if width == 64 else 2
                assert list(map(float,actual[begin:begin+2])) == want, (width,text,want,actual)
            count += len(rows)
    print(f'{len(cases)} lexical inputs matched SXML and {count} exact IEEE midpoint cases passed on all three targets')

    (app/'app.xml').write_text('<application><interface entry="run"><record name="Input">'
        '<field name="text" type="string"/><field name="real" type="f64"/></record>'
        '<function name="run" params="Input" result="seq:bool"/></interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('''declare variable $text as xs:string external;
        declare variable $real as xs:double external;
        let $d:=xs:decimal($text), $f:=xs:float($real), $nan:=xs:double('NaN')
        return ($d eq $real,$d lt $real,$d ge $real,$real gt $d,$real le $d,
          $d eq $f,$d lt $f,$d gt $f,deep-equal($real,$d),atomic-equal($d,$real),
          $d le $nan,$nan ge $d,$nan ne $d,$d lt xs:double('INF'),xs:double('-INF') lt $d,
          16777217 gt xs:float(16777216),16777217 eq xs:float(16777216),
          map:contains(map:entry($d,1),$real),map:contains(map:entry($real,1),$d),
          count(distinct-values(($d,$real))) eq 1,map:size(map:put(map:entry($d,1),$real,2)) eq 1,
          map:size(map:remove(map:entry($real,1),$d)) eq 0)''')
    make(app, app/'out')
    inputs, expected = [], []
    with localcontext() as ctx:
        ctx.prec = 2400
        for value in [0.0,-0.0,0.1,-0.1,1.,-1.,float.fromhex('0x1p-1074'),
                      float.fromhex('0x1p-1022'),float.fromhex('0x1.fffffffffffffp+1023')] + [
                struct.unpack('>d',((rng.randrange(2047)<<52) | rng.getrandbits(52) |
                             (rng.getrandbits(1)<<63)).to_bytes(8,'big'))[0] for _ in range(24)]:
            exact = Decimal.from_float(value)
            try:
                single = Decimal.from_float(struct.unpack('>f',struct.pack('>f',value))[0])
            except OverflowError:
                single = Decimal('Infinity').copy_sign(exact)
            epsilon = Decimal(1).scaleb(exact.adjusted()-820)
            for d in (exact, exact-epsilon, exact+epsilon, -exact, Decimal(str(value))):
                inputs.append({'text':format(d,'f'),'real':value})
                expected.append([d==exact,d<exact,d>=exact,exact>d,exact<=d,
                                 d==single,d<single,d>single,d==exact,d==exact,
                                 False,False,True,True,True,True,False]+[d==exact]*5)
    for row, got, want in zip(inputs,targets(app/'out',inputs),expected,strict=True):
        assert got == want, (row,got,want)
    print(f'{len(inputs)} mixed-radix comparisons matched the exact mathematical values on all three targets')
