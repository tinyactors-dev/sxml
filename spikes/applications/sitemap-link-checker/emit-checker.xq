(: Bind a site's canonical page keys at build time. JSON serialization quotes the keys. :)
declare variable $dir external;
let $keys := json-doc(concat($dir, "/keys.json"))
return string-join((
  concat("const pages = new Set(", serialize($keys, map { "method": "json" }), ");"),
  "",
  "export function checkLink(source, at, href, target) {",
  "  if (pages.has(target)) return null;",
  "  return { source, at, href, target };",
  "}"
), codepoints-to-string(10))
