declare variable $probes external;
declare variable $rows external;
declare variable $keys external;
<site>
  <people>{for $i in 1 to xs:integer($probes)
           return <person id="p{$i}"/>}</people>
  <closed_auctions>{
    for $i in 1 to xs:integer($rows)
    let $id := 'p' || (($i - 1) mod xs:integer($keys) + 1)
    return <closed_auction><buyer person="{$id}"/><buyer person="{$id}"/></closed_auction>
  }</closed_auctions>
</site>
