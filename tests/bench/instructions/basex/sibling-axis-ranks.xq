let $people := /site/people/person
return for $offset in 1 to 300
return $people[$offset * 61] ! (
  count(preceding-sibling::person),
  count(following-sibling::*),
  count(preceding-sibling::node())
)
