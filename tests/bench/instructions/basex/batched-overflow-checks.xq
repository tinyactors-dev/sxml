let $source := (1 to 180000) ! ((. * .) mod 8191),
    $column := $source ! (. + 533 - (. mod 7) + 99 - 131 + (. mod 13) - . + 7)
return (sum($column), $column[256], $column[last()])
