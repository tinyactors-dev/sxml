let $lexicals := ("12.3300", "-09.271", "4.5", "0.00", "  +.1250  ", "0.00025"),
    $column := for $row in 1 to 100000
               return xs:decimal($lexicals[$row mod 6 + 1])
return (sum($column), avg($column), $column[5], $column[last()])
