declare variable $factor external;
let $scale := xs:integer($factor),
    $adjust := $scale + 1,
    $convert := function($item as xs:integer) as xs:integer { $item * $scale + $adjust },
    $values := for $i in 1 to 50000 return $convert($i)
return (sum($values), $values[last()])
