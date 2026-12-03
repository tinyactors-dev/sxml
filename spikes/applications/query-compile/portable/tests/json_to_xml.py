"""Exercise lexical JSON values, duplicate policies, and node navigation with dynamic input."""
from pathlib import Path
import tempfile
import json
from coverage import BIND,compare
from check import make,targets

inputs = ['null','"x"','""','false','[]','{}','-0','0.999999999999999999999E-10000',
          '[true,"x",null,[0.1],{},[]]','{"z":[0, 1], "a":{"b":true}}',
          '{"a":1,"a":[2,3],"a":{}}',r'{"a":1,"\u0061":2}',
          r'{"\t":"\u0000","\\":"\n","😀":"\uD83D\uDE00","bad":"\uDEAD"}',
          json.dumps({str(i):i for i in range(30)}),
          '', 'nul', '[1,]', '{"a":1,}', '"bad', '00', '[1e]', '[false] null']
query=BIND+'''
let $text:=$s?1,$opt:=$s?2,
    $opts:=switch($opt) case 'fallback' return {'fallback':fn($x){'['||$x||']'}}
              case 'escape' return {'escape':true()} case 'none' return ()
              default return {'duplicates':$opt}
return (try {
    let $doc:=json-to-xml($text,$opts)
    return (for $n in $doc/descendant::* return
        (local-name($n),string(namespace-uri($n)),count($n/ancestor::*),string($n/@key),string($n/@escaped-key),
         string($n/@escaped),string($n),count($n/*)),
        try {xml-to-json($doc)} catch * {local-name-from-QName($err:code)})
} catch * {local-name-from-QName($err:code)},
try {local-name(json-to-xml($text)/*)} catch * {local-name-from-QName($err:code)},
count(json-to-xml(()))) ! string(.)'''
with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    compare(work,'json-to-xml',query,[[s,opt] for s in inputs for opt in ('none','escape')] +
            [[inputs[10],opt] for opt in ('reject','retain','use-first','use-last')] + [[inputs[12],'fallback']])
    app=work/'validate';app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="bool" result="seq:string"/></interface><query source="test.xq"/></application>')
    (app/'test.xq').write_text('declare variable $v external; try {local-name(json-to-xml("[0]",{"validate":$v})/*)} catch * {local-name-from-QName($err:code)}')
    make(app,app/'out','checked')
    assert targets(app/'out',[False,True])==[['array'],['FOJS0004']]
