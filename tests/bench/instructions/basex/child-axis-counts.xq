let $people := /site/people/person
return for $offset in 1 to 300
return $people[$offset * 61] ! (
  count(parent::people/child::person),
  count(parent::people/child::node())
)
