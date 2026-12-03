from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'type-information',BIND+'''
        let $t:=xs:int($s?1), $d:=xs:date($s?2), $s1:=xs:token($s?3), $xml:=<r a="x">txt<!--c--></r>
        return (type-of(()),type-of($t),type-of(($t,$d,$d,$s1,$t)),type-of(($xml,$xml/@*,$xml/node())),
                type-of(($t,$t)),type-of((map{},[],abs#1,jtree([]))),type-of(xs:QName("xs:int")),
                type-of(xs:unsignedLong(123)),type-of(xs:double($t)),type-of(xs:decimal($t)))''',
        [['-7','-0004-02-29',' ABC '],['2147483647','2000-01-01Z','1'],['0','1970-01-01','']])
