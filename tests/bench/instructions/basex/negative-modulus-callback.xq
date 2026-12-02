let $r := for-each(-50000 to 49999, fn($x) { ($x * 193 + 8192) mod -65521 }),
    $sample := reverse(subsequence($r, 1733, 90000))
return (count($r), $r[1733], sum($r), sum($sample), avg($r))
