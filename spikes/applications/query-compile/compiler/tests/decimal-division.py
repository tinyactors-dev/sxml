"""Replay full-width, rounding and leading-zero cases against native SXML."""
import json
from pathlib import Path
import random
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

limit = 2**32 - 1
rng = random.Random(137)
edges = [0, 1, 2, 3, 7, 10, 31, 2**31, 429496729, 429496730, limit-1, limit]
pairs = [[n,d] for n in edges for d in edges if d]
pairs += [[rng.randrange(limit+1), rng.randint(1,limit)] for _ in range(256)]
with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app / 'app.xml').write_text('<application><interface entry="run"><function name="run" '
        'params="seq:u32" result="string"/></interface><query source="main.xq"/></application>')
    (app / 'main.xq').write_text('declare variable $s as xs:integer* external; '
                                 'string(exactly-one($s[1]) div exactly-one($s[2]))')
    make(app, app / 'out')
    query = app / 'reference.xq'
    query.write_text('serialize(array{for $pair in (' +
                     ','.join(f'[{n},{d}]' for n,d in pairs) +
                     ') return string($pair?1 div $pair?2)},map{"method":"json"})')
    expected = json.loads(execute([SXML, 'xquery', '--method=text', query]))
    actual = targets(app / 'out', pairs)
    assert len(expected) == len(actual) == len(pairs)
    for pair, got, want in zip(pairs, actual, expected):
        assert got == want, (pair, got, want)
    print(f'{len(pairs)} word quotients agreed with native SXML on C, standalone JS and Wasm')

    (app / 'app.xml').write_text('<application><interface entry="run"><function name="run" '
        'params="array:string" result="seq:string"/></interface><query source="main.xq"/></application>')
    arithmetic = '''let $a:=xs:decimal($s(1)), $b:=xs:decimal($s(2))
        return ($a + $b, $a - $b, $a * $b, 2 * $b, $a - 3) ! string(.)'''
    (app / 'main.xq').write_text('declare variable $s as array(xs:string) external; ' + arithmetic)
    make(app, app / 'out')
    values = ['0', '-0.000', '1', '-1', '-99.999', '100', '+099.90', '-.00020',
              '0.' + '0'*69 + '7', '9'*76 + '.99', '-' + '9'*68 + '.1']
    decimals = [[a,b] for a in values for b in values]
    def operand():
        digits = ''.join(str(rng.randrange(10)) for _ in range(rng.randint(1, 90)))
        point = rng.randrange(len(digits)+1)
        return rng.choice(['','-']) + digits[:point] + '.' + digits[point:]
    decimals += [[operand(), operand()] for _ in range(128)]
    query.write_text('serialize(array{for $s in (' +
        ','.join(json.dumps(row) for row in decimals) +
        ') return array{' + arithmetic + '}},map{"method":"json"})')
    expected = json.loads(execute([SXML, 'xquery', '--method=text', query]))
    actual = targets(app / 'out', decimals)
    for pair, got, want in zip(decimals, actual, expected, strict=True):
        assert got == want, (pair, got, want)
    print(f'{len(decimals)} decimal operand pairs agreed on sums, differences and products across all targets')
