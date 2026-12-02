let $prices := (12.33, -9.271, 4.5, 0.00),
    $column := for $i in 1 to 120000 return $prices[1 + $i mod 4]
return (sum($column), avg($column), $column[3], $column[last()])
