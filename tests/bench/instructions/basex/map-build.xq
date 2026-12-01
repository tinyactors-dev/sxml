let $map := map:build(1 to 10000)
return (map:size($map), $map(1), $map(10000), sum(map:keys($map)))
