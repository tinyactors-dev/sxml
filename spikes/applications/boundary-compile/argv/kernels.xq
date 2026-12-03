declare function local:test($op) {
  string-join((
    concat("count($w) ", if ($op/self::prefix) then "ge " else "eq ", $op/literal/@size),
    for $b at $i in $op/literal/byte return concat("$w[", $i, "] eq ", $b)
  ), " and ")
};
<kernels>{
  for $op in /word-loop/case
  let $test := $op/*[1], $action := translate(local-name($op/*[2]), "-", "_")
  return <function name="{$action}" returns="bool">
    <param name="w" type="octets"/>
    <xpath>{string-join((if ($test/self::any) then $test/* else $test) ! concat("(",local:test(.),")"), " or ")}</xpath>
  </function>
}</kernels>
