"""Replay full-width, rounding and leading-zero cases against native SXML."""
import json
from pathlib import Path
import random
import struct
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
        return (($a + $b, $a - $b, $a * $b, 2 * $b, $a - 3) ! string(.),
            try {string($a div $b)} catch err:FOAR0001 {'zero'},
            try {string($a idiv $b)} catch err:FOAR0001 {'zero'},
            try {string($a mod $b)} catch err:FOAR0001 {'zero'})'''
    (app / 'main.xq').write_text('declare variable $s as array(xs:string) external; ' + arithmetic)
    make(app, app / 'out')
    values = ['0', '-0.000', '1', '-1', '-99.999', '100', '+099.90', '-.00020',
              '0.' + '0'*69 + '7', '9'*76 + '.99', '-' + '9'*68 + '.1']
    decimals = [[a,b] for a in values for b in values]
    decimals += [[str(n), str(2**k)] for k in (48, 49, 50, 51) for n in (1, 3, 5, 7, -1)]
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
    print(f'{len(decimals)} decimal operand pairs agreed on arithmetic including div, idiv and mod across all targets')

    limit_query = """let $a:=xs:decimal($s(1)), $b:=xs:decimal($s(2)) return (
        try {string-length(string($a div $b))} catch err:FOAR0002 {0},
        try {string-length(string($a idiv $b))} catch err:FOAR0002 {0},
        try {string-length(string($a mod $b))} catch err:FOAR0002 {0}) ! string(.)"""
    (app / 'main.xq').write_text('declare variable $s as array(xs:string) external; ' + limit_query)
    make(app, app / 'out')
    tiny = '0.' + '0'*9998 + '1'
    boundaries = [['1', tiny], ['99', tiny], ['-' + '9'*10000, '1']]
    query.write_text('serialize(array{for $s in (' + ','.join(json.dumps(row) for row in boundaries)
                     + ') return array{' + limit_query + '}},map{"method":"json"})')
    expected = json.loads(execute([SXML, 'xquery', '--method=text', query]))
    assert targets(app / 'out', boundaries) == expected
    print('Decimal division and overflow at the native 10,000-digit limit agreed on all targets')

    (app / 'app.xml').write_text('<application><interface entry="run"><function name="run" '
        'params="f64" result="seq:string"/></interface><query source="main.xq"/></application>')
    (app / 'main.xq').write_text('declare variable $x as xs:double external; '
        '(string(xs:integer($x)), try {string(xs:integer(xs:float($x)))} catch err:FOCA0002 {"infinity"})')
    make(app, app / 'out')
    floats = [0.0, -0.0, 0.9999999999999999, -1.9999999999999998,
              float.fromhex('0x1.fffffffffffffp+1023')]
    for exponent in range(2047):
        bits = rng.getrandbits(1) << 63 | exponent << 52 | rng.getrandbits(52)
        floats.append(struct.unpack('>d', bits.to_bytes(8,'big'))[0])
    for x, got in zip(floats, targets(app / 'out', floats), strict=True):
        try:
            single = str(int(struct.unpack('>f', struct.pack('>f', x))[0]))
        except OverflowError:
            single = 'infinity'
        assert got == [str(int(x)), single], (x, got)
    print(f'{len(floats)} IEEE inputs across every finite binary64 exponent truncated exactly on all three targets')

    (app / 'app.xml').write_text('<application><interface entry="run"><function name="run" '
        'params="array:string" result="seq:string"/></interface><query source="main.xq"/></application>')
    def divide_real(cast):
        return f"""let $a:=xs:{cast}($s(1)), $b:=xs:{cast}($s(2)) return (
            try {{string($a idiv $b)}} catch err:FOAR0001 {{"zero"}} catch err:FOAR0002 {{"invalid"}},
            string($a mod $b))"""
    formula = '(' + divide_real('double') + ', ' + divide_real('float') + ')'
    (app / 'main.xq').write_text('declare variable $s as array(xs:string) external; ' + formula)
    make(app, app / 'out')
    generated = (app / 'out' / 'app.mjs').read_text()
    core = (app / 'out' / 'app.c').read_text()
    assert ' % fp_unpack64' in generated and 'f_binary_mod_into' not in generated
    assert 'f_binary_mod_into' in core
    samples = ['0', '-0', '1', '-1', '3', '-0.125', '0.1', 'NaN', 'INF', '-INF',
               '1.7976931348623157e308', '5e-324', '1.0000000000000002',
               '3.4028234663852886e38', '1.401298464324817e-45', '1.6777217e7']
    real_pairs = [[a,b] for a in samples for b in samples]
    def real_operand():
        return repr(struct.unpack('>d', rng.getrandbits(64).to_bytes(8,'big'))[0]).replace('nan','NaN')
    real_pairs += [[real_operand(),real_operand()] for _ in range(128)]
    for start in range(0, len(real_pairs), 48):
        batch = real_pairs[start:start+48]
        query.write_text('serialize(array{for $s in (' + ','.join(json.dumps(row) for row in batch)
                         + ') return array{' + formula + '}}, map{"method":"json"})')
        expected = json.loads(execute([SXML,'xquery','--method=text',query]))
        for pair, got, want in zip(batch, targets(app / 'out',batch), expected, strict=True):
            assert got == want, (pair, got, want)
    print(f'{len(real_pairs)} IEEE operand pairs agreed for float and double integer division and remainder')
