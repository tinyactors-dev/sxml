"""Apply compiled serialization to runtime XDM values on all targets."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'serialize',BIND+'''
        let $s1 := $s?1, $sep := $s?2,
            $e := <q:r xmlns:q="urn:q" value="{$s1}"><e xmlns="urn:a">{$s1}</e><child/></q:r>,
            $nodes := (1,2,document {$e},text {''},3,[4,(),[5]],comment {'ok'},processing-instruction pi {''}),
            $f := serialize#1
        return (serialize($e),serialize($e/*[1]), $f($nodes), serialize((1,document {},2)),serialize(jtree([1,2])),
            serialize($nodes,{'method':'text','item-separator':$sep}),
            serialize($nodes,{'method':'xml','item-separator':$sep}),
            serialize($nodes,{}),serialize((),()),
            serialize((1,2),{'item-separator':()}),
            serialize((1,2),{'item-separator':xs:anyURI($sep)}),
            serialize((1,2),{'item-separator':xs:untypedAtomic($sep)}),
            serialize(1,{'item-separator':codepoints-to-string(1)}),
            try {serialize($nodes,{'item-separator':<s/>})} catch * {local-name-from-QName($err:code)},
            try {serialize($e/@value)} catch * {local-name-from-QName($err:code)},
            try {serialize({'x':1})} catch * {local-name-from-QName($err:code)},
            try {serialize(codepoints-to-string(1))} catch * {local-name-from-QName($err:code)})''',
        [['cat','/'],['猫"&< >','&'],['\r\n\t\u0080\u2028',''],['','-']])

    compare(Path(tmp),'serialize-json',BIND+"""
        let $x := $s?1, $yes := $s?2 eq 'yes',
            $v := [(), true(), 1234567890123, xs:decimal('1.234'), xs:float('0.1'),
                   xs:double('-0'), xs:double('INF'),xs:double('-INF'),xs:double('NaN'),
                   $x, [1,2], map{'text':$x},document {<r a="{$x}">{$x}</r>},
                   xs:QName('fn:null'), jtree([1,2])],
            $options := {'method':'json','indent':$yes,'escape-solidus':$yes}
        return (serialize($v,$options), serialize((1,{},[1,2]),{'method':'json','json-lines':true(),'indent':true()}),
            serialize((),{'method':'json'}),serialize((),{'method':'json','json-lines':true()}),
            serialize([1,2],{'method':'json','indent':xs:untypedAtomic(if ($yes) then ' true ' else '0')}),
            try {serialize(map{1:1,'1':2},{'method':'json','allow-duplicate-names':$yes})} catch * {local-name-from-QName($err:code)},
            try {serialize([(1,2)],$options)} catch * {local-name-from-QName($err:code)},
            try {serialize(attribute a {'v'},$options)} catch * {local-name-from-QName($err:code)},
            try {serialize(name#1,$options)} catch * {local-name-from-QName($err:code)},
            try {serialize($x,{'method':'json','indent':$x})} catch * {local-name-from-QName($err:code)})""",
        [['cat','yes'],['a/猫"\\','no'],['\n\t\r\u0080','yes'],['','no']])
