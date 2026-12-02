let $base := map:build(1 to 10000, fn($i) { $i }, fn($i) { $i * 3 })
return (
  sum(for $i in 1 to 200 return
    let $changed := map:put($base, $i, -$i)
    return map:get($changed, $i) + map:get($changed, 10000)),
  count(for $i in 1 to 200 return
    map:remove($base, $i)[not(map:contains(., $i))][map:size(.) eq 9999]),
  map:get($base, 1)
)
