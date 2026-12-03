"""Select a backing-table provider with a scalar public interface."""
import json
from pathlib import Path
import tempfile
from check import COMPILER, TEST, execute

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="u32" result="u32"/><memory initial-pages="32" maximum-pages="128"/><maps internal-native="host-table" internal-javascript="host-table"/></interface><query source="app.xq"/></application>')
    (app/'app.xq').write_text("""declare variable $i as xs:integer external;
        let $old := map{$i : ($i,$i+1),true():3},
            $more := map:put($old,'nested',map{'key':$i}),
            $json := parse-json('{"num":'||$i||'}',map{'number-format':'adaptive'})
        return $old($i)[2] + $more?nested?key + xs:integer($json?num) + map:size($old) + 2""")
    out=app/'out'
    execute([COMPILER/'compile',app,'--target','all','--out',out])
    assert json.loads((out/'interface.json').read_text())['maps']['imports']==['app_map_store']
    imports={row.split()[-1] for row in execute(['nm','-u',out/'libapp.a'],text=True).splitlines() if row.split()[:1]==['U']}
    assert imports=={'app_map_store'}
    execute(['cc','-I',out,TEST/'map_storage.c',out/'libapp.a','-o',out/'test'])
    execute([out/'test'])
    execute(['node',TEST/'map_storage.mjs',out])
    (app/'app.xq').write_text('declare variable $i as xs:integer external; $i+1')
    execute([COMPILER/'compile',app,'--target','native','--out',out])
    assert json.loads((out/'interface.json').read_text())['maps']['imports']==[]
    print('Internal native map storage exercised scalar, numeric, nested, JSON and error paths on C, standalone JS and Wasm')
