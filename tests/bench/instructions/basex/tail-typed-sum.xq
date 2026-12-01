declare function local:sum($left as xs:integer, $total as xs:integer) as xs:integer {
  if ($left eq 0) then $total
  else local:sum($left - 1, $total + $left)
};
local:sum(25000, 0)
