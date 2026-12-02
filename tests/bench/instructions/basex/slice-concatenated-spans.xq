let $sequence := (1 to 800000, 1200001 to 2000000, -800000 to -1),
    $crossing := subsequence($sequence, 799999, 800004),
    $suffix := $sequence[position() ge 800001],
    $tail := subsequence($sequence, 1600001, 800000)
return (count($crossing), $crossing[1], $crossing[3], $crossing[last()],
        count($suffix), $suffix[800001], sum($tail))
