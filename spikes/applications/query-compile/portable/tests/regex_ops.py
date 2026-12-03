"""Cross-check specialized regex searches on runtime Unicode inputs on each backend."""
from pathlib import Path
import tempfile
from check import targets
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text(r'''declare variable $s as xs:string external;
        (string-join(tokenize($s),'|'),string-join(tokenize($s,'\s+'),'|'),
         string-join(tokenize($s,'\.'),'|'),string-join(tokenize($s,''),'|'),
         string-join(tokenize('🔥a🔥',$s,'q'),'|'), string(matches('🔥a🔥',$s,'q')),
         string(matches($s,'\.')),string(matches($s,'\s+')))''')
    compile_all(app,app/'out')
    import re
    def expected(s):
        parts=re.split(r'[ \t\r\n]+',s) if s else []
        quoted='|'.join('🔥a🔥'.split(s) if s else '🔥a🔥')
        return ['|'.join(filter(None,parts)),'|'.join(parts),'|'.join(s.split('.')),
                '|'.join(s),quoted,str(s in '🔥a🔥').lower(),str('.' in s).lower(),
                str(bool(re.search(r'[ \t\r\n]',s))).lower()]
    cases=['','a','🔥','🔥a','a🔥','🔥a🔥','..','.a.', '  x\r\n y\t','\t','\xa0x\xa0','é🔥.𐐷']
    assert targets(app/'out',cases)==list(map(expected,cases))
    print(f'{len(cases)} Unicode inputs for literal, quoted and whitespace regular expressions on C, JS and Wasm')
