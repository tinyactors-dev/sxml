"""Exercise the runtime codecs through the public compiler and each target."""
import base64
import json
from pathlib import Path
import random
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

rng = random.Random(543)
blocks = [b'', bytes(range(256)), bytes(reversed(range(256)))]
blocks += [bytes([i]) for i in range(256)]
blocks += [rng.randbytes(n) for n in range(2, 129)]
with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app / 'app.xml').write_text('<application><interface entry="run"><function name="run" '
        'params="array:string" result="seq:string"/></interface><query source="main.xq"/></application>')
    body = '''(try {string(xs:hexBinary(xs:base64Binary($s(1))))} catch err:FORG0001 {"invalid"},
               try {string(xs:base64Binary(xs:hexBinary($s(2))))} catch err:FORG0001 {"invalid"})'''
    (app / 'main.xq').write_text('declare variable $s as array(xs:string) external; ' + body)
    out = app / 'out'
    make(app, out)
    rows, expected = [], []
    for data in blocks:
        b64 = base64.b64encode(data).decode()
        hexdigits = data.hex()
        rows.append([' \t' + '\n'.join(b64[i:i+7] for i in range(0,len(b64),7)) + ' ', '\t' + hexdigits + '\n'])
        expected.append([hexdigits.upper(), b64])
    for i in range(0,len(rows),48):
        assert targets(out, rows[i:i+48]) == expected[i:i+48]
    print(f'{len(rows)} binary values matched independent hex and Base64 encoders on all three targets')

    alphabet = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/'
    invalid = ['a', 'YQ', 'YQ=', 'YQ===', 'YQ=A', 'YQ==A', '====', 'A===', 'AB?D', 'éAAA', 'Y\u00a0Q==']
    invalid += ['A' + digit + '==' for i,digit in enumerate(alphabet) if i % 16]
    invalid += ['AA' + digit + '=' for i,digit in enumerate(alphabet) if i % 4]
    invalid_hex = ['a', 'ab c', 'a b', '+0', 'zz', '０a', '0x01', '01\u00a002']
    rows = [[value,invalid_hex[i % len(invalid_hex)]] for i,value in enumerate(invalid)]
    oracle = app / 'oracle.xq'
    oracle.write_text('serialize(array{for $s in (' + ','.join(json.dumps(pair,ensure_ascii=False) for pair in rows) +
                      ') return array{' + body + '}},map{"method":"json"})')
    expected = json.loads(execute([SXML,'xquery','--method=text',oracle]))
    assert expected == [['invalid','invalid'] for _ in rows]
    assert targets(out,rows) == expected
    print(f'{len(rows)} pairs of invalid spellings raised the native XDM error on all targets')

    (app / 'main.xq').write_text('declare variable $s as array(xs:string) external; '
        'let $a:=xs:base64Binary("AP8="), $b:=xs:hexBinary("00ff") '
        'return (string($a), string($b), string($a eq $b))')
    make(app, out)
    assert targets(out, [[]]) == [['AP8=', '00FF', 'true']]
    for name in ('app.c','app.mjs'):
        assert 'f_decode_' not in (out / name).read_text()
    print('A closed binary literal was linked without a runtime decoder on each target')
