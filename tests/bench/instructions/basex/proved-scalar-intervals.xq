let $source := -150000 to 150000,
    $column := $source ! (((. + 3) * (. - 17) + 29 * .) * 3 - .)
return (sum($column), $column[150000], $column[last()])
