"""Compare structural, named and recursive XDM records on all three targets."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'records',"""
declare record local:R (key as xs:string, count as xs:integer?, values as array(xs:double*));
declare record local:Child (value as xs:string, next as local:Child?);
declare record local:Text(value as xs:string);
declare record local:Int(value as xs:integer);
declare function local:choose($x as (local:Int | local:Text | element())) {type-of($x)};
declare function local:read($v as local:R) { $v };
declare function local:tree($v as local:Child) { $v };
declare function local:child-node($v as jnode(*,record(value as xs:string,next as local:Child?))) { $v };
"""+BIND+"""
let $raw := {'key':xs:anyURI('here'), 'values':[(),(1,xs:untypedAtomic($s?1))]},
    $r := try {local:read($raw)} catch * {()},
    $tree := local:tree({'value':$s?1,'next':{'value':'leaf'}}),
    $plain := {'value':'v','next':()},
    $json := parse-json('{"x":3}')
return (
    local:choose({'value':xs:untypedAtomic($s?1)}), local:choose(local:Text($s?1)),
    local:choose(<element/>),try {local:choose({'surplus':1})} catch * {local-name-from-QName($err:code)},
    count($r), $r instance of local:R, $raw instance of local:R, $plain instance of record(*),
    $tree instance of record(*), $tree instance of record(value as xs:string,next as local:Child?),
    $tree instance of record(value as xs:string), $tree instance of local:R,
    local:child-node(jtree([$tree])/child::*)?value,
    $tree?next instance of local:Child, $tree?next?value, map:keys($tree), type-of($tree),
    $json instance of record(*), type-of($json),
    try {$tree?unknown} catch * {local-name-from-QName($err:code)},
    try {$tree(7)} catch * {local-name-from-QName($err:code)},
    map:get($tree,'unknown','absent'),map:contains($tree,'unknown'),
    type-of(map:remove($tree,'missing')),map:remove($tree,'value') instance of record(*),
    type-of(map:merge(({},$tree,{'value':2}))), map:merge(($tree,{'extra':1})) instance of record(*),
    map:merge(($tree,$tree),{'duplicates':'use-last'}) instance of record(*),
    if (exists($r)) then (map:keys($r), $r?values instance of array(xs:double*),
        $r?values?*, $r?key instance of xs:string, map:contains($r,'count'),
        $r instance of record(key as xs:string,count as xs:integer?,values as array(*))) else (),
    try {local:read(map:put($raw,'surplus',()))?key} catch * {local-name-from-QName($err:code)},
    try {local:tree({'value':('x','y')})?value} catch * {local-name-from-QName($err:code)},
    local:R($s?1,(),[]) instance of local:R
) ! string(.)""",[['0'],['2.5'],['bad'],['NaN']])
