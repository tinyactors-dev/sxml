"""Check map boundary layouts, JS representations, C symbols and core Wasm imports."""
from pathlib import Path
import tempfile
from check import COMPILER, TEST, execute

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'main.xq').write_text('declare variable $input as map(*) external; '
                               'map:put($input,"added",(count(map:keys($input)),9))')
    for native, js in [('arena','map'), ('host','object')]:
        options = '' if native=='arena' else f'<maps native="{native}" javascript="{js}"/>'
        (app/'app.xml').write_text('<application><interface entry="run">'
            '<function name="run" params="map:seq:u32" result="map:seq:u32"/>'
            + '<memory initial-pages="32" maximum-pages="128"/>' + options + '</interface><query source="main.xq"/></application>')
        out = app/native
        execute([COMPILER/'compile',app,'--target','all','--out',out])
        symbols = {line.split()[-1] for line in execute(['nm','-u',out/'libapp.a'],text=True).splitlines()
                   if line.split()[:1]==['U']}
        assert symbols == ({'app_map_entries','app_map_create'} if native=='host' else set()), symbols
        execute(['cc','-I',out,TEST/'map_boundary.c',out/'libapp.a','-DMAP_HOST='+str(int(native=='host')),'-o',out/'test'])
        execute([out/'test'])
        execute(['node',TEST/'map_boundary.mjs',out,native])
        print(f'{native}: native C, JS and Wasm map round trip passed',flush=True)

    for name,param,result,query in [
        ('input','map:u32','u32','map:size($input)'),
        ('output','u32','map:u32','map:entry("answer",$input)'),
        ('unused','u32','u32','$input')]:
        (app/'main.xq').write_text('declare variable $input as '+
            ('map(*)' if name=='input' else 'xs:integer')+' external; '+query)
        (app/'app.xml').write_text('<application><interface entry="run">'
            f'<function name="run" params="{param}" result="{result}"/>'
            '<memory initial-pages="32" maximum-pages="128"/><maps native="host"/>'
            '</interface><query source="main.xq"/></application>')
        out=app/name
        execute([COMPILER/'compile',app,'--target','all','--out',out])
        execute(['node',TEST/'map_direction.mjs',out,name])
        print(f'{name}: only reachable map adapters required',flush=True)
