declare function local:read($map, $rounds, $total) {
  if ($rounds eq 0) then $total
  else local:read($map, $rounds - 1, $total + count(map:items($map)))
};
local:read(map:build(1 to 20000, fn($i) { $i }, fn($i) { $i }), 30, 0)
