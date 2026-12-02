let $pool := for $i in 1 to 1009
             let $v := (($i * 1193) mod 2017) - 1008
             return $v * (10.0, 0.00017, 47.003, 0.32, 0.00000032)[$i mod 5 + 1],
    $input := for $i in 1 to 80000 return $pool[($i * 691) mod 1009 + 1],
    $sorted := sort($input)
return ($sorted[1], $sorted[20000], $sorted[40000], $sorted[60000], $sorted[last()], sum($sorted))
