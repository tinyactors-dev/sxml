module namespace layout = "urn:example:be-layout";
(: Executable meaning of this tiny language, independent of the C code generator. :)
declare function layout:read($record as element(record), $bytes as xs:integer*) as map(*) {
  let $needed := xs:integer(sum($record/*/@bits ! xs:integer(.))) idiv 8
  return if (count($bytes) lt $needed) then map{"tag":"need-more","val":$needed - count($bytes)}
  else map{"tag":"ready","val":map:merge(
    for $field in $record/field
    let $start := xs:integer(sum($field/preceding-sibling::*/@bits ! xs:integer(.)))
    let $width := xs:integer($field/@bits)
    let $value := sum(for $i in 0 to ($width - 1)
      let $p := $start + $i
      let $bit := ($bytes[($p idiv 8) + 1] idiv xs:integer(math:pow(2, 7 - ($p mod 8)))) mod 2
      return $bit * xs:integer(math:pow(2, $width - $i - 1)))
    return map:entry(string($field/@name), $value)
  )}
};
