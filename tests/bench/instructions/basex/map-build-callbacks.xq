let $map := map:build(1 to 10000, fn($item, $position) { ($item * 37 + $position) mod 9973 },
  fn($item) { $item * 4 + 1 })
return (map:size($map), map:get($map, 38), sum(map:keys($map)))
