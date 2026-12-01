declare option output:method "text";
string-join(
  for $auction in /site/closed_auctions/closed_auction
  where xs:decimal($auction/price) ge 100
  return concat($auction/itemref/@item, "|", $auction/buyer/@person, "|", $auction/price),
  codepoints-to-string(10)
)
