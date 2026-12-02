let $values := (1 to 100000) ! ((. * .) mod 100003),
    $slice := subsequence($values, 20001, 60000)
return (sum($slice), avg($slice), min($slice), max($slice), $slice[1000])
