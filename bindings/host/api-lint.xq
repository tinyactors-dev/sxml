(: Checks bindings/host/api.xml (the context item) against the C headers as clang
   reads them (bindings/host/api-describe.mjs, one c-api/1 JSON file per header,
   in api.xml's order): the same functions with the same return and parameter
   types, the same types with the same fields and constants, and the same
   constant values. Matches tinyscript/spec/api-lint.xq. :)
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

declare function local:fields($fields) as xs:string* {
  $fields ! (string(?name) || ': ' || string(?type))
};

declare function local:compare($what as xs:string, $spec as xs:string*, $header as xs:string*) as xs:string* {
  if (deep-equal($spec, $header)) then ()
  else $what || ': api.xml has [' || string-join($spec, ', ') || '], the header [' || string-join($header, ', ') || ']'
};

declare function local:names($what as xs:string, $spec as xs:string*, $header as xs:string*) as xs:string* {
  $spec[not(. = $header)] ! ($what || ' ' || . || ' is in api.xml, not in the header'),
  $header[not(. = $spec)] ! ($what || ' ' || . || ' is in the header, not in api.xml')
};

let $differences := (
  if (count($descriptions) ne count($headers)) then
    'expected ' || count($headers) || ' descriptions, got ' || count($descriptions)
  else (),
  for $header at $i in $headers
  let $description := $descriptions[$i]
  let $path := string($header/@path)
  let $scope := string(($header/@scope, 'full')[1])
  let $operations := $api/operations/operation[local:header(.) = $path]
  let $types := $api/types/*[local:header(.) = $path]
  let $functions := $description?functions?*
  let $declared := $description?types?*
  return (
    if ($scope = 'full') then (
      local:names($path || ': function', $operations/@name ! string(.), $functions?name),
      local:names($path || ': type', $types/@name ! string(.), $declared?name),
      for $function in $functions
      let $operation := $operations[@name = $function?name]
      where exists($operation)
      return (
        local:compare($function?name || ' returns', string($operation/@returns), string($function?returns)),
        local:compare($function?name || ' parameters', $operation/param ! (@name || ': ' || @type), local:fields($function?params?*))
      ),
      for $type in $declared
      let $spec := $types[@name = $type?name]
      where exists($spec)
      return (
        local:compare($type?name || ' kind', local-name($spec) ! (if (. = 'record') then string($spec/@kind) else .),
          string($type?kind)),
        if ($spec/self::record) then
          local:compare($type?name || ' fields', $spec/field ! (@name || ': ' || @type), local:fields($type?fields?*))
        else if ($spec/self::enum) then
          local:compare($type?name || ' constants', $spec/constant ! (@name || ' = ' || @value),
            (for $c in $type?constants?* return $c || ' = ' || $description?constants?*[?name = $c]?value))
        else if ($spec/self::alias) then
          local:compare($type?name || ' type', string($spec/@type), string($type?type))
        else ()
      )
    ) else (
      (: scope="enums": verify every declared enum from this header matches clang's enum and values. :)
      for $spec in $types
      let $type := $declared[?name = string($spec/@name)]
      return
        if (empty($type)) then
          $path || ': enum ' || $spec/@name || ' is in api.xml, not in the header'
        else if (not($spec/self::enum) or string($type?kind) ne 'enum') then
          $path || ': ' || $spec/@name || ' must be an enum in both api.xml and the header'
        else
          local:compare($type?name || ' constants', $spec/constant ! (@name || ' = ' || @value),
            (for $c in $type?constants?* return $c || ' = ' || $description?constants?*[?name = $c]?value))
    )
  ),
  (: The receiver is what the first parameter points to. :)
  for $operation in $api/operations/operation[@receiver]
  let $object := $api/objects/object[@name = $operation/@receiver]
  where not(replace($operation/param[1]/@type, '^const |[ *]+$', '') = $object/@type)
  return $operation/@name || ': its receiver ' || $operation/@receiver || ' is not its first parameter'
)
return if (empty($differences)) then 'api: bindings/host/api.xml matches the headers&#10;'
       else error(QName('', 'API'), 'bindings/host/api.xml differs from the headers:&#10;  ' ||
         string-join($differences, '&#10;  '))
