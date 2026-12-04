"""Compare both dynamic Unicode case conversions against SXML for every XML character."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app / 'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" '
        'result="seq:string"/></interface><query source="main.xq"/></application>')
    # Exercise both tables in the opposite order to their generation.
    (app / 'main.xq').write_text('declare variable $text as xs:string external; (lower-case($text),upper-case($text))')
    make(app, app / 'out')
    oracle = 'declare variable $s external; serialize([lower-case($s),upper-case($s)],map{"method":"json"})'
    def compare(inputs):
        want = [json.loads(execute([SXML, 'xquery', '--method=text', '--param=s=' + s, '--expression=' + oracle]))
                for s in inputs]
        got = targets(app / 'out', inputs)
        for source, actual, expected in zip(inputs, got, want, strict=True):
            assert actual == expected, 'case mismatch in block starting with ' + repr(source[:1])

    compare(['', 'İßﬃΐ😀', 'ΣΟΣ', 'e\u0301', '\t\n\r'])
    count = 0
    for start, end in [(1, 0xd800), (0xe000, 0xfffe), (0x10000, 0x110000)]:
        for batch in range(start, end, 65536):
            inputs = [''.join(map(chr, range(lo, min(lo+8192,end))))
                      for lo in range(batch, min(batch+65536,end), 8192)]
            compare(inputs)
            count += sum(map(len,inputs))
    print(f'Upper and lower case matched SXML for all {count} XML 1.1 characters on C, JS and Wasm')
