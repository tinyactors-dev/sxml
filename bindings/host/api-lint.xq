(: Checks the shared enums of bindings/host/api.xml (the context item) against
   the C headers as clang reads them (bindings/host/api-describe.mjs, one
   c-api/1 JSON file per <header>, in api.xml's order): the same enums with the
   same constants and values. api-core-lint.xq checks <core>. :)
declare default element namespace "https://www.tinyactors.dev/ns/sxml/api";
declare option Q{http://www.w3.org/2010/xslt-xquery-serialization}method "text";
(: Space-separated paths to the c-api/1 JSON descriptions, one per <header>. :)
declare variable $described external;

declare variable $api := /api;
declare variable $headers := $api/headers/header;
declare variable $descriptions := tokenize(normalize-space($described)) ! json-doc(.);

declare function local:header($node as element()) as xs:string {
  ($node/@header, $headers[1]/@path)[1]
};

declare function local:compare($what as xs:string, $spec as xs:string*, $header as xs:string*) as xs:string* {
  if (deep-equal($spec, $header)) then ()
  else $what || ': api.xml has [' || string-join($spec, ', ') || '], the header [' || string-join($header, ', ') || ']'
};

let $differences := (
  if (count($descriptions) ne count($headers)) then
    'expected ' || count($headers) || ' descriptions, got ' || count($descriptions)
  else (),
  for $header at $i in $headers
  let $description := $descriptions[$i]
  let $path := string($header/@path)
  let $types := $api/types/*[local:header(.) = $path]
  let $declared := $description?types?*
  (: Every enum api.xml declares from this header matches clang's enum and values. :)
  for $spec in $types
  let $type := $declared[?name = string($spec/@name)]
  return
    if (empty($type)) then
      $path || ': enum ' || $spec/@name || ' is in api.xml, not in the header'
    else if (string($type?kind) ne 'enum') then
      $path || ': ' || $spec/@name || ' must be an enum in the header'
    else
      local:compare($type?name || ' constants', $spec/constant ! (@name || ' = ' || @value),
        (for $c in $type?constants?* return $c || ' = ' || $description?constants?*[?name = $c]?value))
)
return if (empty($differences)) then 'api: bindings/host/api.xml matches the headers&#10;'
       else error(QName('', 'API'), 'bindings/host/api.xml differs from the headers:&#10;  ' ||
         string-join($differences, '&#10;  '))
