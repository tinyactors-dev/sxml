"""Exercise dynamic composite casts and castability, including nested QName scopes."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'composite-cast',"""
declare namespace p="urn:p"; declare namespace q="urn:p";
declare record local:Point(x as xs:integer, y as xs:double?);
"""+BIND+"""
let $s1 := $s?1, $s2 := $s?2, $v := {'x':$s1,'z':42},
    $nested := [[xs:untypedAtomic($s1),$s2],[]], $keys := map{$s1 : 1,$s2 : 2}
return (
    $v castable as local:Point, try {let $r := $v cast as local:Point return
      ($r instance of local:Point,$r?x,map:contains($r,'z'),map:contains($r,'y'))} catch * {local-name-from-QName($err:code)},
    $nested castable as array(array(xs:double)),
    try {($nested cast as array(array(xs:double)))?*?*} catch * {local-name-from-QName($err:code)},
    $keys castable as map(xs:QName,xs:string),
    try {let $m := $keys cast as map(xs:QName,xs:string)
         return (map:keys($m) ! namespace-uri-from-QName(.),$m?* instance of xs:string*)} catch * {local-name-from-QName($err:code)},
    try { $s1 cast as (xs:integer | xs:boolean) } catch * {local-name-from-QName($err:code)},
    try { type-of($s1 cast as (xs:integer | xs:string)) } catch * {local-name-from-QName($err:code)},
    try { $s1 cast as enum('red','1') } catch * {local-name-from-QName($err:code)},
    try { ([1,$s1,true()] cast as array(xs:numeric))?* ! type-of(.) } catch * {local-name-from-QName($err:code)},
    try { let $f := xs:numeric#1 return (type-of($f($s1)), string(xs:numeric($s1))) }
        catch * {local-name-from-QName($err:code)},
    () castable as array(*)?, () castable as array(*),
    (jtree([['1']])/1 cast as array(xs:integer))?1
) ! string(.)""",[['2','3.5'],['01','1'],['red','blue'],['p:x','q:x'],['p:x','y'],['z:x','x'],['NaN','INF']])
