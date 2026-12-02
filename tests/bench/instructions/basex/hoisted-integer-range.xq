let $values := (1 to 1000000) ! (. * -3 + 1)
return (count($values), sum($values), $values[12345], reverse($values)[2])
