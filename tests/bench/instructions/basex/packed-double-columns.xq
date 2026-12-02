let $values := (1 to 100000) ! (xs:double((. * 8191) mod 100003) div 73e0),
    $column := $values[1025 to 99000]
return (sum($column), avg($column), min($column), max($column),
        array:size(array { $column }), $column[17], $column[last()])
