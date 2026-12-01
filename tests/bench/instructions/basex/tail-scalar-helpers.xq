declare function local:next($n as xs:integer) as xs:integer {
  $n - 1
};
declare function local:weight($n as xs:integer, $total as xs:integer) as xs:integer {
  let $term := 2 * $n + 1
  return $total + $term
};
declare function local:sum($left as xs:integer, $total as xs:integer) as xs:integer {
  if ($left eq 0) then $total
  else local:sum(local:next($left), local:weight($left, $total))
};
local:sum(30000, 0)
