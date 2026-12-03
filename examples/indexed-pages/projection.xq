import module namespace rows = "urn:sxml:example:integer-pages" at "integer-pages.xqm";

declare namespace file = "http://expath.org/ns/file";
declare namespace bin = "http://expath.org/ns/binary";
declare option output:method "text";
declare variable $store as xs:string external;
declare variable $operation as xs:string external;
declare variable $id as xs:integer external := 0;
declare variable $root := $store || "/";
declare variable $layout := map {
  "records": $root || "nodes.bin",
  "pages": $root || "node-pages.bin",
  "blocks": $root || "node-blocks.bin",
  "magic": xs:hexBinary("4f534d50524f4a31"),
  "row-width": 16,
  "rows-per-page": 128,
  "pages-per-block": 128,
  "fields": [[8, 4], [12, 4]]
};

declare function local:primary-ways() as array(xs:integer)* {
  let $count := min((32, file:size($root || "primary.bin") idiv 16))
  let $data := file:read-binary($root || "primary.bin", 0, $count * 16)
  for $row in 0 to ($count - 1)
  let $offset := $row * 16
  return [bin:unpack-integer($data, $offset, 8, "LE"),
          bin:unpack-integer($data, $offset + 8, 4, "LE")]
};

declare function local:refs($ways as array(xs:integer)*) as xs:integer* {
  if (empty($ways)) then ()
  else let $start := $ways[1](1)
       let $last := $ways[last()]
       let $span := $last(1) + $last(2) - $start
       let $near := $span le 16384
       let $window := if ($near) then file:read-binary($root || "refs.bin", $start * 8, $span * 8) else ()
       for $way in $ways
       let $base := if ($near) then ($way(1) - $start) * 8 else 0
       let $source := if ($near) then $window else file:read-binary($root || "refs.bin", $way(1) * 8, $way(2) * 8)
       return for $ref in 0 to ($way(2) - 1)
              return bin:unpack-integer($source, $base + $ref * 8, 8, "LE")
};

if ($operation eq "lookup") then string-join(
  for $node in rows:lookup($id, $layout)
  return string-join($node?* ! string(.), "|"), codepoints-to-string(10))
else if ($operation eq "join") then
  let $ways := local:primary-ways()
  let $ids := distinct-values(local:refs($ways))
  let $nodes := rows:lookup($ids, $layout)
  return string-join(("ways=" || count($ways),
                      "distinct-refs=" || count($ids),
                      "resolved=" || count($nodes),
                      "latitude-total=" || sum($nodes?2) div 10000000,
                      "longitude-total=" || sum($nodes?3) div 10000000), codepoints-to-string(10))
else if ($operation eq "validate") then
  if (empty(rows:lookup((), $layout))
      and file:size($root || "ways.bin") mod 24 eq 0 and file:size($root || "refs.bin") mod 8 eq 0
      and file:size($root || "relations.bin") mod 8 eq 0 and file:size($root || "primary.bin") mod 16 eq 0
      and file:is-file($root || "way-tags.bin"))
  then "Valid OSM projection"
  else error((), "Invalid OSM projection")
else error((), "Unknown projection operation: " || $operation)
