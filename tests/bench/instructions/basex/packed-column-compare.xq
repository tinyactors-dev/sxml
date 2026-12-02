let $even := (1 to 1800) ! (. * . * 2),
    $odd := (1 to 1800) ! (. * . * 2 + 1)
return ($even = $odd, $odd = $even,
        $even < $odd, $odd > $even, $even != $odd,
        $odd = 6480001, 6480000 = $odd)
