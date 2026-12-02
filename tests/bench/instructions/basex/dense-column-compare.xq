let $even := (1 to 150000) ! ((. * . mod 65521) * 2),
    $odd := (1 to 150000) ! ((. * . mod 65521) * 2 + 1)
return ($even = $odd, $odd = $even, $even < $odd)
