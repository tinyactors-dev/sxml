"""Compile dynamic integer pictures and compare typed results and errors on each target."""
from coverage import BIND, compare
from pathlib import Path
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'integer-pictures',BIND+'''
    let $n:=xs:integer($s?1), $p:=$s?2
    return try {format-integer($n,$p,'en')} catch * {local-name-from-QName($err:code)}''',[
        ['13','000'],['-128','1;o'],['123456789','0,0,00,0'],['10','9#'],['1024','16^x:xx'],
        ['17','2^XX:X'],['-2147483649','1'],['9007199254740993','#,##0'],['12345','###𐄀0,00'],
        ['31','𐒠𐒠'],['123','𐒠0'],['0','Ww;o'],['349','Ww'],['11121','w;o'],['0','i'],['3999','I'],
        ['24','Α'],['50','①'],['14','一'],['21','16^xx;o'],['33','1a'],['2','Ww;o('],['123456','0;00;'],
        ['1000000',''],['-2','invalid'],['4321','A'],['999','Ww;o'],['-123','𝟢𝟣𝟢'],['52','11^XX'],
        ['123456789012345678901','w'],['0','⑴'],['1000000000000','一']])
