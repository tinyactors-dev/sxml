declare option output:method "text";
declare variable $operation as xs:string external;
declare variable $id as xs:string external := "";

if ($operation = ("lookup", "full")) then
  let $nodes := db:attribute("osm", $id, "id")/parent::node[parent::osm]
  return if ($operation eq "full") then serialize(
           <matches>{$nodes}</matches>, map {"method": "xml", "omit-xml-declaration": true()})
         else string-join(
           for $node in $nodes
           return string-join(($node/@id, $node/@lat ! xs:integer(xs:decimal(.) * 10000000),
                                $node/@lon ! xs:integer(xs:decimal(.) * 10000000)) ! string(.), "|"),
           codepoints-to-string(10))
else
  let $ways := (db:attribute("osm", "primary", "v")/parent::tag[@k = "highway"]
               /parent::way[parent::osm])[position() le 32]
  let $refs := distinct-values($ways/nd/@ref ! string(.))
  let $nodes := db:attribute("osm", $refs, "id")/parent::node[parent::osm]
  return string-join((
    "ways=" || count($ways),
    "distinct-refs=" || count($refs),
    "resolved=" || count($nodes),
    "latitude-total=" || sum($nodes/@lat ! xs:decimal(.)),
    "longitude-total=" || sum($nodes/@lon ! xs:decimal(.))
  ), codepoints-to-string(10))
