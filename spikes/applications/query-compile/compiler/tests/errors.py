"""Uncaught errors must agree with the generated host contract on every target."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import TEST, execute, make

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    out = app / 'out'
    (app / 'app.xml').write_text('<application><interface entry="run"><function name="run" params="u32" '
        'result="u32"/></interface><query source="main.xq"/></application>')
    (app / 'main.xq').write_text('''declare variable $n as xs:integer external;
        if ($n eq 0) then (try {error(QName('urn:z','alt:missing'))} catch * {string-length(string($err:code))})
        else if ($n eq 1) then error(QName('urn:z','z:missing'))
        else if ($n eq 2) then error(QName('urn:a','a:missing'),'unavailable',17)
        else if ($n eq 3) then error(QName('http://www.w3.org/2005/xqt-errors','err:XTTE0990'))
        else if ($n eq 5) then error(QName('urn:z','alt:missing'))
        else error()''')
    make(app, out)
    by_code = json.loads((out / 'interface.json').read_text())['errors']
    by_name = {name: int(code) for code, name in by_code.items()}
    assert len(by_name) == len(by_code)
    assert by_name['FOER0000'] == 111
    for i,name in enumerate(['Q{urn:z}missing','Q{urn:a}missing','XTTE0990','FOER0000','Q{urn:z}missing'], 1):
        code = by_name[name]
        result = execute(['node', TEST/'targets.mjs', out, f'--expect-error={code}'], input=json.dumps([i]).encode())
        assert json.loads(result) == [code], (name, code, result)
    print('All three targets reported the manifest code for each uncaught error')
