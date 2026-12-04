import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
import module namespace e="urn:sxml:compiler:emit" at "emit.xqm";
declare variable $part external;
declare variable $program external := "";
declare function local:j($value) {serialize(string($value),{'method':'json'})};
let $a:=/application,$i:=$a/interface,$source:=($a/query,$a/stylesheet),$mem:=$i/memory,
    $entry:=exactly-one($i/function[@name=$i/@entry]),$input:=string(($i/@input,$entry/@params)[1]),
    $functions:=if ($program ne '') then e:functions(doc($program)/program) else (),
    $clock:=exists($functions//clock-instant),$stores:=$functions//map-store,
    $imports:=(m:imports($i),if (e:stores($stores,false())) then 'app_map_store' else ())
return switch (string($part))
case 'request' return string-join((local-name($source),string(($source/@source,$source/@generator)[1]),
    string($source/@generator),string($source/transform/@source),string($source/transform/@stylesheet),
    string($mem/@initial-pages),string($mem/@maximum-pages),string($entry/@name),string($source/@initial-template),string($source/@input),string($source/@initial-mode),string(exists($source/static-param))),'&#10;')
case 'json' return
  '{ "input":'||local:j($input)||',"output":'||local:j($entry/@result)||',"errors":{'||
  string-join(doc($program)/program/errors/error ! (local:j(@code)||':'||local:j(
    if (@uri='http://www.w3.org/2005/xqt-errors') then @name else 'Q{'||@uri||'}'||@name)),',')||'},"records":{'||
  string-join(for $r in $i/record return local:j($r/@name)||':{'||
      string-join(for $f in $r/field return local:j($f/@name)||':'||local:j($f/@type),',')||'}',',')||'}'||
  (if ($clock) then ',"clock":"unix-milliseconds"' else '')||(if ($mem) then ',"memory":{"initialPages":'||xs:integer($mem/@initial-pages)||',"maximumPages":'||xs:integer($mem/@maximum-pages)||'}' else '')||
  (if ($i/maps or starts-with($input,'map:') or starts-with($entry/@result,'map:')) then
    ',"maps":{"javascript":'||local:j(($i/maps/@javascript,'map')[1])||',"native":'||local:j(($i/maps/@native,'arena')[1])||
    ',"imports":['||string-join($imports ! local:j(.),',')||']'||
    (if ($i/maps/@internal-javascript='host-table') then ',"javascriptImports":['||(if (e:stores($stores,true())) then '"store"' else '')||']' else '')||'}' else '')||'}'
case 'header' return string-join(($imports ! m:declaration(.),if ($clock) then doc('clock-abi.xml')/intrinsics/text[@part='header']/string() else ()),'&#10;')
default return error((),'Unknown contract operation')
