declare function local:mix($value as xs:integer) as xs:integer {
  if ($value gt 900000) then ($value idiv 7) + 13
  else (($value * 3 + 17) mod 1000003) - 5
};
declare function local:loop($value as xs:integer, $rounds as xs:integer) as xs:integer {
  if ($rounds eq 0) then $value
  else local:loop(local:mix(local:mix(local:mix($value))), $rounds - 1)
};
local:loop(5, 20000)
