let $values := (1 to 1000000) ! ((. * 14 + 1) mod 35),
    $selected := $values[. eq 22],
    $sample := $values ! (. mod 7)
return (count($selected), sum($selected), some $x in $values satisfies $x eq 20,
        every($values, fn($x) { $x eq 22 }), count($sample), sum($sample))
