"""Check nested function conversions, map key collisions and collection cardinality."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'collection-coercion',"""
declare function local:table($m as map(xs:integer,array(xs:double*))) { $m };
declare function local:strings($a as array(xs:string?)*) { $a };
declare function local:typed($m as map(xs:string,xs:positiveInteger)) { $m };
"""+BIND+"""
let $x := $s?1, $key := xs:untypedAtomic('01'),
    $input := map{$key : [xs:integer(4),(),(xs:untypedAtomic($x),2)]},
    $collide := map{$key : [1],1 : [2]}
return (
    try {let $m := local:table($input)
         return (map:keys($m) instance of xs:integer, $m(1) instance of array(xs:double*),
                 ($m(1)?*) ! string(.))} catch * {local-name-from-QName($err:code)},
    try {local:table($collide) => map:size()} catch * {local-name-from-QName($err:code)},
    local:strings(([],[xs:anyURI('abc'),(),<n>{$x}</n>]))?* ! string(.),
    try {array:size(local:strings([('x',$x)]))} catch * {local-name-from-QName($err:code)},
    try {let $m := local:typed(map{xs:anyURI('a'):xs:untypedAtomic($x)})
         return ($m?a instance of xs:positiveInteger,map:keys($m) instance of xs:string)}
         catch * {local-name-from-QName($err:code)},
    $input instance of map(xs:integer,array(xs:double*))
) ! string(.)""",[['7'],['-2'],['0'],['3.5'],['NaN'],['bad']])
