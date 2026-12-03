import module namespace p = "urn:sxml:example:indexed-pages" at "pages.xqm";

declare option output:method "text";
declare variable $manifest as xs:string external;
declare variable $operation as xs:string external := "lookup";
declare variable $id as xs:integer external := 0;
declare variable $name as xs:string external := "node";
declare variable $namespace as xs:string external := "";
declare variable $metrics as xs:string external := "no";
declare variable $projection as xs:string external := "node";

let $index := p:manifest($manifest)
let $result :=
  if ($operation eq "lookup") then p:lookup($index, QName($namespace, $name), $id)
  else if ($operation eq "join") then p:join($index)
  else error((), "Unknown operation: " || $operation)
let $answer :=
  if ($operation eq "join") then $result?text
  else if ($projection eq "coordinates") then string-join(
    for $node in $result?nodes
    return string-join(($node/@id, $node/@lat ! xs:integer(xs:decimal(.) * 10000000),
                         $node/@lon ! xs:integer(xs:decimal(.) * 10000000)) ! string(.), "|"),
    codepoints-to-string(10))
  else serialize(<matches>{$result?nodes}</matches>, map {"method": "xml", "omit-xml-declaration": true()})
return
  if ($metrics eq "yes")
  then serialize(map {"answer": $answer, "pages": array {$result?entries/@href ! string(.)},
                      "directories": array {$result?blocks/@href ! string(.)}}, map {"method": "json"})
  else $answer
