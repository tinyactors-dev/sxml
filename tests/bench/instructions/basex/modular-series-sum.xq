let $r := (-500000 to 499999) ! ((. * 193 + 8192) mod 65521),
    $sample := reverse(subsequence($r, 1733, 900000))
return (count($r), $r[1733], sum($r), sum($sample), avg($r))
