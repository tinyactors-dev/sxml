"""Use dynamic lexical QNames and compare namespace nodes and maps with SXML."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

query=BIND+'''
let $root := <root xmlns="urn:default" xmlns:p="urn:paper"><p:child/></root>,
    $doc := parse-xml('&lt;r xmlns:q="urn:q"&gt;&lt;q:child/&gt;&lt;/r&gt;'),
    $p := $s?1, $lex := $s?2
for $e in ($root,$root/*,$doc/*/*) return (
    sort(in-scope-prefixes($e)),
    sort(map:keys(in-scope-namespaces($e))) ! (. instance of xs:NCName),
    try {namespace-uri-for-prefix($p,$e)} catch err:XPTY0004 {'invalid prefix'},
    try {expanded-QName(resolve-QName($lex,$e))}
        catch err:FOCA0002 {'invalid lexical name'} catch err:FONS0004 {'unbound'}) ! string(.)'''
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'namespaces',query,[['p','p:child'],['','child'],['xml','xml:lang'],['q','q:v'],
                                         ['bad p','bad:x:y'],['absent','ns:missing']])
