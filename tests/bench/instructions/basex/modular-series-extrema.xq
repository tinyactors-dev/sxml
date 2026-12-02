let $r := (-500000 to 499999) ! ((. * 104729 + 1) mod 2147483629),
    $s := reverse(subsequence($r, 12553, 750000))
return (min($r), max($r), min($s), max($s))
