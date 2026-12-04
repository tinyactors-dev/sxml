"""Runtime branches select among ordinary independently compiled specializations."""
from pathlib import Path
from tempfile import TemporaryDirectory
from coverage import BIND,compare
from check import make,targets

with TemporaryDirectory() as tmp:
    work=Path(tmp)
    compare(work,'optional-xml',BIND+'''
        let $a:='<a/>'[$s?1='a'],
            $b:=if ($s?1='x') then '<broken>' else if ($s?1='b') then '<b/>' else $a
        return try { (count(parse-xml($a)),string(parse-xml-fragment($b)/*/name())) ! string(.) }
               catch * {local-name-from-QName($err:code)}''',[['a'],['b'],['x'],['none']])
    compare(work,'patterns',BIND+'''
        let $pattern:=if ($s?1='a') then '^a' else if ($s?1='invalid') then '[' else 'b$',
            $flags:=if ($s?2='fold') then 'i' else ''
        return try {(matches($s?3,$pattern,$flags),
                     regex($pattern,$flags)?matches($s?3)) ! string(.)}
               catch * {local-name-from-QName($err:code)}''',
            [['a','fold','Apple'],['a','','Apple'],['b','','tub'],['invalid','fold','test']])
    app=work/'indirect';app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="string"/></interface><query source="read.xq"/></application>')
    (app/'read.xq').write_text('''declare variable $name external;
        declare function local:open($file){string(doc($file)/*)};
        local:open(if ($name='a') then 'a.xml' else 'b.xml')''')
    for name in ('a','b'):(app/(name+'.xml')).write_text('<r>'+name+'</r>')
    make(app,app/'out','checked')
    for name in ('a','b'):(app/(name+'.xml')).unlink()
    assert targets(app/'out',['b','a'])==['b','a']
