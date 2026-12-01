declare option output:method "xml";
declare variable $copies external;
declare variable $divisor external;

declare function local:copy-id($id as attribute(), $copy as xs:integer) as attribute() {
  attribute {node-name($id)} {concat(string($id), "-", $copy)}
};

let $people := /site/people/person
let $auctions := /site/closed_auctions/closed_auction
return <site>{
  <people>{
    for $copy in 1 to xs:integer($copies)
    for $person in subsequence($people, 1, count($people) idiv xs:integer($divisor))
    return <person>{
      $person/@* except $person/@id,
      $person/@id ! local:copy-id(., $copy),
      $person/node()
    }</person>
  }</people>,
  <closed_auctions>{
    for $copy in 1 to xs:integer($copies)
    for $auction in subsequence($auctions, 1, count($auctions) idiv xs:integer($divisor))
    return <closed_auction>{
      $auction/@*,
      for $child in $auction/node()
      return if ($child instance of element(buyer)) then <buyer>{
        $child/@* except $child/@person,
        $child/@person ! local:copy-id(., $copy),
        $child/node()
      }</buyer> else $child
    }</closed_auction>
  }</closed_auctions>
}</site>
