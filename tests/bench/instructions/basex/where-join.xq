declare option output:method "text";
let $auctions := /site/closed_auctions/closed_auction
return string-join(
  for $person in /site/people/person
  for $auction in $auctions
  where $auction/buyer/@person = $person/@id
  return concat($person/@id, "|", $auction/itemref/@item),
  codepoints-to-string(10)
)
