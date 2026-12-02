declare option output:method "text";

let $osm := /osm
return string-join((
  "nodes=" || count($osm/node),
  "ways=" || count($osm/way),
  "relations=" || count($osm/relation)
), codepoints-to-string(10))
