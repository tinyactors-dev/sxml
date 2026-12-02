declare function local:buyer($a) { $a/buyer/@person };
declare function local:id($p) { $p/@id };
let $auctions := /site/closed_auctions/closed_auction
return sum(
  for $person in /site/people/person
  return count($auctions[local:buyer(.) = local:id($person)])
)
