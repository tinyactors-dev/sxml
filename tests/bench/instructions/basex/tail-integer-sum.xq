declare function local:sum($left, $total) {
  if ($left eq 0) then $total
  else local:sum($left - 1, $total + $left)
};
local:sum(100000, 0)
