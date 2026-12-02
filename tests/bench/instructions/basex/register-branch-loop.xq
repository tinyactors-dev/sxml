declare function local:step($value as xs:integer, $rounds as xs:integer) as xs:integer {
  if ($rounds eq 0) then $value
  else local:step(
    if ($value ge 1000000) then $value idiv 7 else $value * 3 + $rounds,
    $rounds - 1)
};
local:step(0, 200000)
