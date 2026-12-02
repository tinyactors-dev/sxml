let $values := (1 to 100000, 200001 to 300000, 500001 to 600000),
    $tail := $values[position() > last() - 3],
    $hole := $values[position() != last() idiv 2],
    $middle := $values[2 * position() = last()]
return ($tail, count($hole), $hole[150000], $middle)
