"""Preserve QName prefixes through element and attribute construction and copying."""
from pathlib import Path
import tempfile
from check import targets
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('''declare variable $s as xs:string external;
        let $inner := element {QName('urn:book', $s||':book')} {
            attribute {QName('urn:key','k:id')} {'A'}, text {'content'}},
            $copy:= element root {$inner}
        return (name($inner),name($copy/*),name($copy/*/@*),
                prefix-from-QName(node-name($copy/*)),string(namespace-uri-from-QName(node-name($copy/*/@*))),
                string(count(node-name($copy/*/text()))),name(()))''')
    compile_all(app,app/'out')
    cases=['p','chapter','β']
    assert targets(app/'out',cases)==[[s+':book',s+':book','k:id',s,'urn:key','0',''] for s in cases]
    print('Constructed and copied node names retain dynamic prefixes on C, JS and Wasm')
