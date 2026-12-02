declare option output:method "text";

string-join(
  for $tag in /osm/way/tag[@k = "highway"]
  group by $class := string($tag/@v)
  order by $class
  return $class || "=" || count($tag),
  codepoints-to-string(10)
)
