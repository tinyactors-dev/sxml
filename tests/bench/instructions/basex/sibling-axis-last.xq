let $sample := /site/people/person[15701 to 15750]
return (
  $sample ! string(preceding-sibling::person[last()]/@id),
  $sample ! string(following-sibling::person[last()]/@id)
)
