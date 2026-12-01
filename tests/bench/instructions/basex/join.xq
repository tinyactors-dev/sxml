declare option output:method "text";
let $auctions := /site/closed_auctions/closed_auction
return string-join(
  for $person in /site/people/person
  let $purchases := $auctions[buyer/@person = $person/@id]
  return concat($person/@id, "|", count($purchases)),
  codepoints-to-string(10)
)
