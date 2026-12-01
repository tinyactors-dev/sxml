let $values := -100000 to 200000
return sum(for $i in $values return $i * 3)
