let $values := (1 to 100000) ! ((. * 104729) mod 8191 - 4096),
    $sorted := sort($values)
return $sorted
