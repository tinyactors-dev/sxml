(: Convert a network-order record to loads, shifts, masks and integer factors. :)
declare function local:power($n) { xs:integer(math:pow(2, $n)) };
declare function local:name($n) { matches(string($n), "^[a-zA-Z][a-zA-Z0-9_]*$") };
declare function local:field($field) {
  let $start := xs:integer(sum($field/preceding-sibling::*/@bits ! xs:integer(.)))
  let $end := $start + xs:integer($field/@bits)
  return <field name="{$field/@name}">{
    for $i in ($start idiv 8) to (($end - 1) idiv 8)
    let $lo := max(($start, 8 * $i))
    let $hi := min(($end, 8 * ($i + 1)))
    return <load byte="{$i}" shift="{($i + 1) * 8 - $hi}"
                 mask="{local:power($hi - $lo) - 1}" factor="{local:power($end - $hi)}"/>
  }</field>
};
let $w := /wire
return if (not($w/@byte-order = "big")) then error((), "Expected big-endian wire layout")
else <plan>{
  for $r in $w/record
  let $bits := sum($r/*/@bits ! xs:integer(.))
  return if ($bits mod 8 ne 0 or empty($r/field) or not(local:name($r/@name)) or
    count(distinct-values($r/field/@name)) ne count($r/field) or
    (some $f in $r/* satisfies (not(local-name($f) = ("field","skip")) or
      ($f/self::field and not(local:name($f/@name))) or xs:integer($f/@bits) lt 1 or xs:integer($f/@bits) gt 32)))
    then error((), "Unsupported wire field layout")
    else <record name="{$r/@name}" bytes="{$bits idiv 8}">{$r/field ! local:field(.)}</record>,
  $w/opening, $w/fragments, $w/frames
}</plan>
