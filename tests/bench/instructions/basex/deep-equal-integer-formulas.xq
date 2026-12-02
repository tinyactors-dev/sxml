let $a := (1 to 200000) ! (. * 7 mod 29),
    $b := (1 to 200000) ! ((. * 36 + 29) mod 29)
return deep-equal($a, $b)
