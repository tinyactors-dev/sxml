"""Compile a closed file bundle and run all targets after the build inputs disappear."""
from pathlib import Path
import tempfile
from check import targets
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp);sub=app/'modules';sub.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<resource uri="https://example.test/records" source="data.json"/>'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('''import module namespace r="urn:r" at "modules/read.xqm";
        declare variable $k as xs:string external;
        (r:lines(),string(unparsed-text-available('bom.txt')),unparsed-text('bom.txt'),
         string(unparsed-binary('blob.bin')),
         string(json-doc('https://example.test/records',{'number-format':'adaptive'})($k)))''')
    (sub/'read.xqm').write_text('''module namespace r="urn:r";
        declare function r:lines(){unparsed-text-lines('lines.txt')};''')
    (sub/'lines.txt').write_bytes('one\r\n\r猫\n'.encode())
    (app/'bom.txt').write_bytes(b'\xef\xbb\xbfhello')
    (app/'blob.bin').write_bytes(bytes([0,255,1,127]))
    (app/'data.json').write_text('{"a":98765432109876543210123456,"b":true,"c":"α"}')
    compile_all(app,app/'build')
    for p in (sub/'lines.txt',app/'blob.bin',app/'bom.txt',app/'data.json'):p.unlink()
    got=targets(app/'build',['a','b','c','unknown'])
    assert got==[['one','','猫','true','hello','AP8Bfw==',v]
                 for v in ['98765432109876543210123456','true','α','']],got
    print('Local module assets and a manifest-bound URI work offline on all three targets')
