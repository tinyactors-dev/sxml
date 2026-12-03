"""Resolve names at build time, then invoke and inspect the functions on live data."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

query = '''declare namespace p="urn:here";
declare %private function local:square($n as xs:integer) as xs:integer { $n * $n };
''' + BIND + """
let $starts := function-lookup(QName('http://www.w3.org/2005/xpath-functions', 'starts-with'), 2),
    $square := function-lookup(xs:QName('local:square'),1),
    $str := function-lookup(xs:QName('xs:string'),1),
    $read := function-lookup(xs:QName('fn:parse-QName'),1),
    $put := function-lookup(xs:QName('map:put'),3)
return (function-name($starts),function-arity($square),$starts($s?1,'x'),
        $square(xs:integer($s?2)), $str($square(2)), $put(map{}, $s?1, $s?2)($s?1),
        namespace-uri-from-QName($read('p:name')),
        $square instance of function(xs:integer) as xs:integer,
        empty(function-lookup(xs:QName('fn:unregistered-lookup-function'), 2)),
        try {$square('wrong')} catch err:XPTY0004 {'type error'}
) ! string(.)"""

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp), 'resolved-lookup', query, [
        ['x','-9'], ['', '0'], ['猫','4294967296'], ['xray','101']])
