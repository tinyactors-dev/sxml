let $people := /descendant::person
return (
  $people instance of element(person)*,
  $people instance of element(person)+,
  count($people treat as element(person)*),
  $people instance of element(other)*
)
