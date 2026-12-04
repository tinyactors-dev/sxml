import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
declare variable $part external;
declare function local:j($value) {serialize(string($value),{'method':'json'})};
let $a:=/application,$i:=$a/interface,$source:=($a/query,$a/stylesheet),$mem:=$i/memory,
    $entry:=exactly-one($i/function[@name=$i/@entry]),$input:=string(($i/@input,$entry/@params)[1])
return switch (string($part))
case 'request' return string-join((local-name($source),string(($source/@source,$source/@generator)[1]),
    string($source/@generator),string($source/transform/@source),string($source/transform/@stylesheet),
    string($mem/@initial-pages),string($mem/@maximum-pages),string($entry/@name),string($source/@initial-template),string($source/@input),string($source/@initial-mode)),'&#10;')
case 'json' return
  '{ "input":'||local:j($input)||',"output":'||local:j($entry/@result)||',"errors":{'||
  string-join(doc('errors.xml')/errors/error ! (local:j(@code)||':'||local:j(@name)),',')||'},"records":{'||
  string-join(for $r in $i/record return local:j($r/@name)||':{'||
      string-join(for $f in $r/field return local:j($f/@name)||':'||local:j($f/@type),',')||'}',',')||'}'||
  (if ($mem) then ',"memory":{"initialPages":'||xs:integer($mem/@initial-pages)||',"maximumPages":'||xs:integer($mem/@maximum-pages)||'}' else '')||
  (if ($i/maps or starts-with($input,'map:') or starts-with($entry/@result,'map:')) then
    ',"maps":{"javascript":'||local:j(($i/maps/@javascript,'map')[1])||',"native":'||local:j(($i/maps/@native,'arena')[1])||
    ',"imports":['||string-join(m:imports($i) ! local:j(.),',')||']}' else '')||'}'
case 'header' return string-join(m:imports($i) ! m:declaration(.),'&#10;')
default return error((),'Unknown contract operation')
