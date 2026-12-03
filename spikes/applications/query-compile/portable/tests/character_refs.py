"""Check runtime HTML character names against Python's independent HTML5 table."""
from html.entities import html5
from pathlib import Path
import tempfile
from check import targets
from checked import compile_all

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="array:string" result="seq:string"/>'
        '</interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text('declare variable $names as array(*) external; '
        'for $name in $names?* return try {char($name)} catch err:FOCH0005 {"unknown"}')
    compile_all(app,app/'out')
    names={name[:-1]:text for name,text in html5.items() if name.endswith(';')}
    names.update({'Unknown':'unknown','Aacute;':'unknown',r'\n':'\n',r'\b':'\b'})
    rows=sorted(names)
    batches=[rows[i:i+200] for i in range(0,len(rows),200)]
    got=targets(app/'out',batches)
    assert got==[[names[name] for name in row] for row in batches]
    print('All 2125 HTML5 names, escapes and unknown names agree on C, JS and Wasm')
