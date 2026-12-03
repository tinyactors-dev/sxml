(: The host supplies normalized page keys and same-origin navigation records. :)
declare variable $dir external;
let $keys := json-doc(concat($dir, "/keys.json"))
let $pages := map:merge(for $key in $keys?* return map:entry($key, true()))
let $batches := json-doc(concat($dir, "/batches.json"))
return serialize(array {
  for $batch in $batches?*
  let $doc := json-doc(concat($dir, "/", $batch))
  for $link in $doc?links?*
  where not(map:contains($pages, $link?target))
  return map {
    "source": $doc?source, "at": $link?at,
    "href": $link?href, "target": $link?target
  }
}, map { "method": "json" })
