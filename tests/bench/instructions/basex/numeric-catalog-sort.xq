for $person in /catalog/person
stable order by xs:integer($person/@score) descending, xs:integer($person/@section) ascending
return string($person/@id)
