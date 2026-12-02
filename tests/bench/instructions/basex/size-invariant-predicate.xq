let $array := array { (1 to 800000) ! (. * 3 + 2) },
    $edited := array:put($array, 400000, ('updated', 3)),
    $joined := array:join(([0], $edited, [()], $array, [9])),
    $items := array:items($joined),
    $flat := array:flatten(([-1], [$joined, [-2]]))
return (count($items), $items[400001], $items[400002], $items[last() + 1 - 1],
        count($flat), $flat[400002], $flat[400003], $flat[last() + 1 - 1])
