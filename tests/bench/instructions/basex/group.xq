declare option output:method "text";
string-join(
  for $item in /site/regions/*/item
  group by $country := string($item/location)
  order by $country
  return concat($country, "|", count($item)),
  codepoints-to-string(10)
)
