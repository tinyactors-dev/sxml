let $r := 1 to 1000000,
    $selected := $r[(. * 14 + 1) mod 35 eq 22]
return (count($selected), $selected[1733], min($selected), max($selected), sum($selected),
        some $x in $r satisfies ($x * 14 + 1) mod 35 eq 20)
