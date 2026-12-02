let $rows := /catalog/person
return sum($rows ! (
  let $value := xs:integer(@score) + xs:integer(@section) * 1024
  return if ($value mod 2 eq 0) then $value else -$value
))
