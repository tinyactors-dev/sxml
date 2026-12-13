(: Checks api.xml's <core> (the context item is api.xml) against include/sxml/
   as clang reads it (api-describe.mjs, one c-api/1 JSON file per header):
   every function with its header, return and parameters, every type with its
   kind and fields, and every crossing consistent with its C type. A header
   change that api.xml does not follow fails here. An entry reviewed against
   the header's comments (no seeded attribute) states everything: who owns each
   handle, counted value and output, and how long each input and view lives. :)
declare default element namespace "https://www.tinyactors.dev/ns/sxml/api";
declare option Q{http://www.w3.org/2010/xslt-xquery-serialization}method "text";
(: Space-separated paths to the c-api/1 JSON descriptions of include/sxml/*.h. :)
declare variable $described external;

declare variable $core := /api/core;
declare variable $descriptions := tokenize(normalize-space($described)) ! json-doc(.);
declare variable $functions := $descriptions ! (for $f in ?functions?* return map:put($f, 'header', ?header));
(: Each type once, with every header that declares it; a definition wins over
   a forward declaration, as xdm.h's sxml_sequence over status.h's. :)
declare variable $types := (
  let $all := $descriptions ! (for $t in ?types?* return map:put($t, 'header', ?header))
  for $name in distinct-values($all?name)
  let $declarations := $all[?name = $name]
  return map:put(($declarations[?kind ne 'opaque'], $declarations)[1], 'headers', sort($declarations?header))
);

declare function local:base($type as xs:string) as xs:string {
  normalize-space(replace(replace(replace($type, '\bconst\b', ''), '\bstruct ', ''), '\*', ''))
};

declare function local:names($what as xs:string, $spec as xs:string*, $header as xs:string*) as xs:string* {
  $spec[not(. = $header)] ! ($what || ' ' || . || ' is in api.xml, not in the headers'),
  $header[not(. = $spec)] ! ($what || ' ' || . || ' is in the headers, not in api.xml')
};

declare function local:compare($what as xs:string, $spec as xs:string*, $header as xs:string*) as xs:string* {
  if (deep-equal($spec, $header)) then ()
  else $what || ': api.xml has [' || string-join($spec, ', ') || '], the header [' || string-join($header, ', ') || ']'
};

(: A crossing must fit the C type it crosses: callbacks are function pointers,
   copies and structs are values, handles point to a declared handle. :)
declare function local:crossing($what as xs:string, $c-type as xs:string, $node as element()) as xs:string* {
  let $crossing := string($node/@crossing)
  let $pointer := contains($c-type, '*')
  let $base := local:base($c-type)
  return (
    if (contains($c-type, '(*)') ne ($crossing = 'callback')) then
      $what || ': crossing ' || $crossing || ' does not fit ' || $c-type
    else if ($crossing = ('copy', 'struct') and $pointer) then
      $what || ': crossing ' || $crossing || ' needs a value, not ' || $c-type
    else if ($crossing = 'view' and $pointer and not(starts-with(normalize-space($c-type), 'const'))) then
      $what || ': crossing view needs a value or a const pointer; ' || $c-type || ' is storage the callee fills (out)'
    else if ($crossing = ('in', 'out', 'state', 'handle') and not($pointer)) then
      $what || ': crossing ' || $crossing || ' needs a pointer, not ' || $c-type
    else if ($crossing = 'handle' and not($base = $core/handle/@type)) then
      $what || ': crossing handle needs a handle type, not ' || $c-type
    else if ($crossing = 'counted' and ($pointer or not($base = $core/counted/@type))) then
      $what || ': crossing counted needs a counted value, not ' || $c-type
    else if ($crossing ne 'counted' and not($pointer) and $base = $core/counted/@type) then
      $what || ': a counted value crosses as counted, not ' || $crossing
    else if ($crossing = 'union' and not(starts-with(normalize-space($c-type), 'union'))) then
      $what || ': crossing union needs a union type, not ' || $c-type
    else if ($crossing = 'struct' and not($base = $core/(struct, interface-operations)/@type)) then
      $what || ': crossing struct needs a struct type, not ' || $c-type
    else if (empty($node/ancestor::*/@seeded) and $crossing = ('counted', 'handle', 'out') and empty($node/@ownership)) then
      $what || ': reviewed, but its crossing ' || $crossing || ' states no ownership'
    else if (empty($node/ancestor::*/@seeded) and $crossing = ('in', 'view') and empty($node/(@lifetime, @until, @kept-by))) then
      $what || ': reviewed, but its crossing ' || $crossing || ' states no lifetime, until or kept-by'
    else ()
  )
};

let $kinds := map { 'handle': 'opaque', 'counted': 'struct', 'enum-type': 'enum', 'struct': 'struct', 'interface-operations': 'struct' }
let $receivers := $core/(handle, counted)/@type
let $differences := (
  local:names('function', $core/function/@name ! string(), $functions?name),
  local:names('type', $core/(* except function)/@type ! string(), $types?name),
  for $f in $functions
  let $spec := $core/function[@name = $f?name]
  let $first := $f?params?*[1]
  where exists($spec)
  return (
    local:compare($f?name || ' header', string($spec/@header), string($f?header)),
    local:compare($f?name || ' returns', string($spec/@returns), string($f?returns)),
    local:compare($f?name || ' parameters', $spec/param ! (@name || ': ' || @c-type),
      $f?params?* ! (?name || ': ' || ?type)),
    if (exists($spec/result) ne ($f?returns ne 'void')) then
      $f?name || ': a <result> is needed exactly when it returns a value' else (),
    local:compare($f?name || ' receiver', string($spec/@receiver),
      string(if (exists($first) and local:base($first?type) = $receivers) then local:base($first?type) else ())),
    for $p in $spec/param return local:crossing($f?name || '(' || $p/@name || ')', $p/@c-type, $p),
    for $r in $spec/result return local:crossing($f?name || ' result', $f?returns, $r)
  ),
  for $t in $types
  let $spec := $core/*[@type = $t?name]
  where exists($spec)
  return (
    local:compare($t?name || ' headers', tokenize($spec/@header), $t?headers),
    local:compare($t?name || ' kind', $kinds(local-name($spec)), string($t?kind)),
    if ($spec/self::counted) then
      local:compare($t?name || ' retain and release', ($spec/@retain, $spec/@release) ! string(),
        ($t?name || '_retain', $t?name || '_release'))
    else (),
    if ($spec/self::struct or $spec/self::interface-operations or $spec/self::counted) then (
      local:compare($t?name || ' fields', $spec/field ! (@name || ': ' || @c-type),
        $t?fields?* ! (?name || ': ' || ?type)),
      for $field in $spec/field
      let $what := $t?name || '.' || $field/@name
      let $signature := $t?fields?*[?name = $field/@name]
      return (
        local:crossing($what, $field/@c-type, $field),
        (: A callback states its parameters and result as a function does. :)
        if ($field/@crossing = 'callback') then (
          local:compare($what || ' parameters', $field/param ! (@name || ': ' || @c-type),
            $signature?params?* ! (?name || ': ' || ?type)),
          if (exists($field/result) ne (string($signature?returns) ne 'void')) then
            $what || ': a <result> is needed exactly when it returns a value' else (),
          for $p in $field/param return local:crossing($what || '(' || $p/@name || ')', $p/@c-type, $p),
          for $r in $field/result return local:crossing($what || ' result', string($signature?returns), $r)
        ) else (),
        (: A union states its members as a struct states its fields. :)
        if ($field/@crossing = 'union') then (
          local:compare($what || ' members', $field/member ! (@name || ': ' || @c-type),
            $signature?members?* ! (?name || ': ' || ?type)),
          for $m in $field/member return local:crossing($what || '.' || $m/@name, $m/@c-type, $m)
        ) else ()
      )
    ) else ()
  )
)
return if (empty($differences)) then
  'api: <core> matches include/sxml/ (' || count($core/function) || ' functions, ' ||
  count($core/(* except function)) || ' types, ' || count($core/*[empty(@seeded)]) || ' reviewed)&#10;'
else error(QName('', 'API'), 'api.xml <core> differs from include/sxml/:&#10;  ' ||
  string-join($differences, '&#10;  '))





