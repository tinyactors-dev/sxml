let $first := for-each(1 to 100000, fn($x, $p) { $x * 3 + $p + 5 })
let $second := $first ! (. * 2 - 3)
return (count($second), $second[1733], min($second), max($second), sum($second))
