declare function local:term($load) {
  let $byte := concat("$b[", xs:integer($load/@byte) + 1, "]")
  let $shift := xs:integer($load/@shift), $mask := xs:integer($load/@mask), $factor := xs:integer($load/@factor)
  let $shifted := if ($shift) then concat("(", $byte, " idiv ", xs:integer(math:pow(2,$shift)), ")") else $byte
  let $masked := if ($mask lt 255) then concat("(", $shifted, " mod ", $mask + 1, ")") else $shifted
  return if ($factor ne 1) then concat("(", $masked, " * ", $factor, ")") else $masked
};
<kernels>{
  for $r in /plan/record, $f in $r/field
  return <function name="value_{$r/@name}_{$f/@name}" returns="u32">
    <param name="b" type="octets" min-count="{$r/@bytes}"/>
    <xpath>{string-join($f/load ! local:term(.), " + ")}</xpath>
  </function>
  , for $record in /plan/record[@name="frame"] return
    <bind-record export="read-header" width="{$record/@bytes}" short="need-more" ready="ready">{
      for $f in $record/field return <field name="{if ($f/@name = 'type') then 'kind' else string($f/@name)}"
        kernel="value_frame_{$f/@name}"/>
    }</bind-record>
}</kernels>
