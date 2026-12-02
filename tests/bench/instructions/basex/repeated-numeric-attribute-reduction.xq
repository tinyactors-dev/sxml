let $rows := /catalog/person
return
  for $multiplier in 1 to 32
  return sum($rows ! (
    let $value := xs:integer(@score) + xs:integer(@section) * $multiplier
    return if ($value mod 2 eq 0) then $value else -$value
  ))
