let $values := (-500000 to 499999) ! ((. * 14 + 1) mod 35),
    $negative := index-of($values, -13),
    $positive := index-of($values, xs:integer(22))
return (count($negative), head($negative), $negative[last()],
        count($positive), head($positive), $positive[last()])
