"""Differential tests for collation-sensitive string search over runtime inputs."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from itertools import product

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

CP = 'http://www.w3.org/2005/xpath-functions/collation/codepoint'
ASCII = 'http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive'
DECL = 'declare variable $text as xs:string external; declare variable $key as xs:string external; declare variable $uri as xs:string external;'
BODY = """try { (contains($text,$key,$uri),starts-with($text,$key,$uri),ends-with($text,$key,$uri),
 substring-before($text,$key,$uri),substring-after($text,$key,$uri),contains((),$key),starts-with($text,()),
 ends-with((),$key),substring-after($text,()),substring-before((),$key),
 translate($text,$key,$uri),translate($text,$key,'😀'),translate((),$key,$uri)) ! string(.) }
 catch err:FOCH0002 { 'collation' }"""

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app / 'app.xml').write_text('<application><interface entry="run"><record name="Inputs"><field name="text" type="string"/>'
        '<field name="key" type="string"/><field name="uri" type="string"/></record>'
        '<function name="run" params="Inputs" result="seq:string"/></interface><query source="main.xq"/></application>')
    (app / 'main.xq').write_text(DECL + BODY)
    text_pairs = [('', ''), ('abc', ''), ('', 'a'), ('a', 'ABC'), ('ABAbaBab', 'aB'), ('ababcababd', 'ababd'),
                  ('ababababa', 'ababa'), ('aaaab', 'aaab'), ('😀πHELloπ', 'helLO'), ('Straße', 'STRASSE'),
                  ('aÉZ', 'éz'), ('x😀y😀', '😀'), ('a\u0308', 'ä'),
                  ('abba😀𐀀x', 'bb😀𐀀😀a'), ('🙃a🙃', '🙃a🙃'), ('apG', 'apG')]
    inputs = [dict(text=text, key=key, uri=uri) for (text,key),uri in product(text_pairs,[CP,ASCII])]
    inputs.append(dict(text='abc', key='b', uri='urn:unknown-collation'))
    make(app, app / 'out')
    results = targets(app / 'out', inputs)
    for row, got in zip(inputs,results,strict=True):
        options = [f'--param={k}={v}' for k,v in row.items()]
        query = DECL + 'serialize(array{' + BODY + '},map{"method":"json"})'
        want = json.loads(execute([SXML,'xquery','--method=text',*options,'--expression=' + query]))
        assert got == want, (row,got,want)
    print(f'{len(inputs)} string-search cases agreed with SXML on all three targets')

    manifest = (app / 'app.xml').read_text().replace('result="seq:string"', 'result="bool"')
    (app / 'app.xml').write_text(manifest)
    (app / 'main.xq').write_text(DECL + 'every $i in 1 to 260 satisfies contains($text,$key,$uri)')
    make(app, app / 'out')
    needle = 'ab' * 2047 + '😀z'
    assert targets(app / 'out', [dict(text='x' + needle, key=needle, uri=CP)]) == [True]
    print('260 searches reused scratch for a 4,096-codepoint needle within the fixed target arena')
