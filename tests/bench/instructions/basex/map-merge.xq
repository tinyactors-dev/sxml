let $seed := map:build(1 to 2000)
let $expanded := map:merge(($seed, for $i in 1750 to 10000 return map{$i: -$i}))
return (map:size($seed), map:size($expanded), $expanded(1750), $expanded(10000), sum(map:keys($expanded)))
