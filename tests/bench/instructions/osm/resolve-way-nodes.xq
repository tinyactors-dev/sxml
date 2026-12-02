declare option output:method "text";

let $ways := /osm/way[tag[@k = "highway"][@v = "primary"]][position() le 32]
let $refs := distinct-values($ways/nd/@ref ! string(.))
let $nodes := /osm/node[@id = $refs]
return string-join((
  "ways=" || count($ways),
  "distinct-refs=" || count($refs),
  "resolved=" || count($nodes),
  "latitude-total=" || sum($nodes/@lat ! xs:decimal(.)),
  "longitude-total=" || sum($nodes/@lon ! xs:decimal(.))
), codepoints-to-string(10))
