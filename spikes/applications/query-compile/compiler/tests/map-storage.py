"""Exercise the typed compiler's internal table ABI independently on each target."""
import json
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import TEST, execute

query = """declare variable $i as xs:integer external;
    let $old := map{$i : ($i,$i+1), true() : (1,2)},
        $more := map:put($old,'label',(3,4)),
        $less := map:merge(map:entries(map:remove($more,true()))),
        $nested := map:entry("enclosed",$less)
    return $old($i)[2] + $nested?enclosed($i)[1] + $more('label')[2] +
           map:size($less) + map:size($more) + map:size($old)"""

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    out = app / 'out'
    for native, js, active in [(True, True, True), (False, True, True),
                                (True, False, True), (True, True, False)]:
        mode = lambda host: 'host-table' if host else 'arena'
        (app / 'app.xml').write_text(
            '<application><interface entry="run"><function name="run" params="u32" result="u32"/>'
            '<memory initial-pages="32" maximum-pages="128"/>'
            f'<maps internal-native="{mode(native)}" internal-javascript="{mode(js)}"/>'
            '</interface><query source="main.xq"/></application>')
        (app / 'main.xq').write_text(query if active else
                                     'declare variable $i as xs:integer external; $i+1')
        execute([ROOT / 'compile', app, '--target', 'all', '--out', out])
        contract = json.loads((out / 'interface.json').read_text())['maps']
        wanted = ['app_map_store'] if active and native else []
        assert contract['imports'] == wanted
        assert contract.get('javascriptImports', []) == (['store'] if active and js else [])
        symbols = [r.split()[-1] for r in execute(['nm', '-u', out / 'libapp.a'], text=True).splitlines()
                   if r.split()[:1] == ['U']]
        assert symbols == wanted, symbols
        if native and active:
            execute(['cc', '-I', out, TEST / 'map_storage.c', out / 'libapp.a', '-o', out / 'native'])
            execute([out / 'native'])
        execute(['node', TEST / 'map_storage.mjs', out,
                 mode(native and active), mode(js and active), '26' if active else '8'])
        print(f'native={mode(native)}, js={mode(js)}, reachable={active}', flush=True)
