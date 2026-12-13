declare namespace m = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
declare namespace r = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
declare namespace rel = "http://schemas.openxmlformats.org/package/2006/relationships";
declare namespace ixml = "http://invisiblexml.org/NS";
declare option output:indent "yes";

declare variable $directory as xs:string external;
declare variable $interface as xs:string external;
declare variable $parse := invisible-xml(unparsed-text("formula.ixml"));
declare variable $functions := map {
  "IF": 3, "ROUND": 2, "PMT": 3, "MIN": 2, "MAX": 2, "SUM": 1, "COUNTIF": 2
};

declare function local:column($name as xs:string) as xs:integer {
  fold-left(string-to-codepoints($name), 0, fn($value, $letter) { $value * 26 + $letter - 64 })
};

declare function local:letters($column as xs:integer) as xs:string {
  if ($column lt 1) then error((), "Reference outside the sheet")
  else
    (if ($column gt 26) then local:letters(($column - 1) idiv 26) else "") ||
    codepoints-to-string(65 + ($column - 1) mod 26)
};

declare function local:coordinates($address as xs:string) as array(*) {
  let $bare := translate($address, "$", "")
  return [local:column(replace($bare, "[0-9]+$", "")),
          xs:integer(replace($bare, "^[A-Z]+", ""))]
};

declare function local:address($reference as xs:string, $offset as array(*)) as xs:string {
  let $coordinate := local:coordinates($reference)
  let $column := $coordinate?1 + (if (starts-with($reference, "$")) then 0 else $offset?1)
  let $row := $coordinate?2 + (if (matches($reference, '[A-Z]\$')) then 0 else $offset?2)
  return
    if ($row lt 1 or $row gt 1048576 or $column gt 16384)
    then error((), "Reference outside the sheet " || $reference)
    else local:letters($column) || $row
};

declare function local:binary($children as element()*, $offset as array(*)) as element() {
  fold-left(1 to (count($children) idiv 2), local:lower($children[1], $offset),
    fn($left, $position) {
      let $operator := $children[$position * 2]
      return <binary op="{$operator}">{$left, local:lower($operator/following-sibling::*[1], $offset)}</binary>
    })
};

declare function local:lower($node as element(), $offset as array(*)) as element() {
  typeswitch($node)
    case element(reference) return <read cell="{local:address(string($node), $offset)}"/>
    case element(number) return <number>{xs:decimal($node)}</number>
    case element(string) return <string>{string($node)}</string>
    case element(unary) return
      fold-right($node/sign, local:lower($node/*[last()], $offset),
        fn($operator, $operand) { <unary op="{$operator}">{$operand}</unary> })
    case element(range) return
      let $start := local:coordinates(local:address(string($node/reference[1]), $offset))
      let $end := local:coordinates(local:address(string($node/reference[2]), $offset))
      let $size := ($end?1 - $start?1 + 1) * ($end?2 - $start?2 + 1)
      return
        if ($start?1 gt $end?1 or $start?2 gt $end?2 or $size gt 10000)
        then error((), "Unsupported range " || string-join($node/reference, ":"))
        else <range>{
          for $row in $start?2 to $end?2
          for $column in $start?1 to $end?1
          return <read cell="{local:letters($column) || $row}"/>
        }</range>
    case element(call) return
      let $name := string($node/@name)
      let $arguments := $node/* ! local:lower(., $offset)
      return
        if (not(map:contains($functions, $name)) or count($arguments) ne $functions($name) or
            ($name eq "COUNTIF" and not(deep-equal($arguments[2], <string>&gt;0</string>))))
        then error((), "Unsupported call " || $name || "#" || count($arguments))
        else <call name="{$name}">{$arguments}</call>
    default return local:binary($node/*, $offset)
};

declare function local:formula($cell as element(m:c), $shared as map(*)) as element() {
  let $formula := $cell/m:f
  let $origin := if ($formula/@t eq "shared" and string($formula) eq "")
                 then $shared(string($formula/@si)) else $formula
  return
    try {
      if (empty($origin) or exists($formula/@t[. ne "shared" and . ne "normal"]))
      then error((), "Unsupported formula type " || $formula/@t)
      else
        let $original := local:coordinates(string($origin/../@r))
        let $current := local:coordinates(string($cell/@r))
        let $offset := [$current?1 - $original?1, $current?2 - $original?2]
        let $parsed := $parse(string($origin))/*
        return
          if (not($parsed/self::formula) or exists($parsed/@ixml:state))
          then error((), "Cannot parse " || string($origin))
          else local:lower($parsed/comparison, $offset)
    } catch * {
      error((), "Loan!" || $cell/@r || " " || $err:description)
    }
};

declare function local:visit($address, $cells, $ancestors, $state) {
  if (map:contains($state?done, $address)) then $state
  else if ($address = $ancestors) then error((), "Circular reference at Loan!" || $address)
  else if (not(map:contains($cells, $address))) then
    error((), "Unknown cell Loan!" || $address || " referenced by Loan!" || $ancestors[last()])
  else
    let $cell := $cells($address)
    let $dependencies := distinct-values($cell//read/@cell ! string())
    let $next := fold-left($dependencies, $state,
      fn($previous, $dependency) {
        local:visit($dependency, $cells, ($ancestors, $address), $previous)
      })
    return map {"order": array:append($next?order, $address),
                "done": map:put($next?done, $address, true())}
};

declare function local:binding($entry as element(), $names as element(m:definedName)*) as element() {
  let $defined := $names[@name = $entry/@name]
  let $definition := string($defined)
  return
    if (not(matches($definition, "^'?Loan'?!\$?[A-Z]+\$?[1-9][0-9]*$")))
    then error((), "Missing or unsupported defined name " || $entry/@name)
    else element {node-name($entry)} {
      $entry/@*, attribute cell {translate(substring-after($definition, "!"), "$", "")}
    }
};

let $workbook := doc($directory || "/workbook.xml")/m:workbook
let $relationships := doc($directory || "/relationships.xml")/rel:Relationships
let $sheets := $workbook/m:sheets/m:sheet
let $target := $relationships/rel:Relationship[@Id = $sheets/@r:id]/@Target/string()
let $worksheet :=
  if (count($sheets) ne 1 or not($sheets/@name eq "Loan") or
      not($target = ("worksheets/sheet1.xml", "/xl/worksheets/sheet1.xml")))
  then error((), "Expected a workbook with a single Loan worksheet at xl/worksheets/sheet1.xml")
  else doc($directory || "/sheet.xml")/m:worksheet
let $schedule := doc($interface)/interface
let $names := $workbook/m:definedNames/m:definedName
let $bindings := ($schedule/input, $schedule/output) ! local:binding(., $names)
let $numeric := $worksheet/m:sheetData/m:row/m:c[m:f or (m:v and (not(@t) or @t eq "n"))]
let $shared := map:merge($numeric/m:f[@t="shared"][string(.) ne ""] !
  map:entry(string(@si), .))
let $cells := $numeric !
  <cell id="{@r}">{
    if (m:f) then (attribute formula {"true"}, local:formula(., $shared))
    else <number>{xs:double(m:v)}</number>
  }</cell>
let $cell-map := map:merge($cells ! map:entry(string(@id), .))
let $order := fold-left(($cells[not(.//range)], $cells[.//range])/@id ! string(),
  map {"order": [], "done": map {}},
  fn($state, $address) { local:visit($address, $cell-map, (), $state) })?order?*
return
  if (some $input in $bindings[self::input]
      satisfies not(map:get($cell-map, string($input/@cell))[not(@formula)]/number))
  then error((), "Every exposed input must refer to a numeric constant")
  else if (some $output in $bindings[self::output]
           satisfies not(map:contains($cell-map, string($output/@cell))))
  then error((), "Every exposed output must refer to a calculated or numeric cell")
  else <program sheet="Loan">
    <interface>{$bindings, $schedule/schedule}</interface>
    <cells>{$order ! $cell-map(.)}</cells>
  </program>
