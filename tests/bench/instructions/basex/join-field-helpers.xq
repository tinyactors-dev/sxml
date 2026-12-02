declare option output:method "text";
declare function local:buyer($a) { $a/buyer/@person };
declare function local:id($p) { $p/@id };
declare function local:purchase-buyer($a) { local:buyer($a) };
let $auctions := /site/closed_auctions/closed_auction
return string-join(
  for $person in /site/people/person
  let $purchases := $auctions[local:purchase-buyer(.) = local:id($person)]
  return concat(local:id($person), "|", count($purchases)),
  codepoints-to-string(10)
)
