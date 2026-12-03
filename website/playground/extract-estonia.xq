declare option output:method "xml";

let $nodes := /osm/node
let $rail := /osm/way[tag[@k = 'railway']/@v = 'rail'][tag[@k = 'usage']/@v = 'main'][not(tag[@k = 'service'])]
let $positions := map:merge($nodes ! map:entry(string(@id), .))
return <estonia>{
  for $node in $nodes
  let $name := string(($node/tag[@k = 'name']/@v)[1])
  let $kind := ($node/tag[@k = 'place'][@v = ('city', 'town', 'village')],
                $node/tag[@k = 'man_made'][@v = 'lighthouse'],
                $node/tag[@k = 'tourism'][@v = 'viewpoint'])[1]/@v
  where exists($kind) and $name ne ''
  order by xs:integer($node/@id)
  return <place id="{$node/@id}" name="{$name}" kind="{$kind}" lat="{$node/@lat}" lon="{$node/@lon}"/>,
  for $way in $rail
  order by xs:integer($way/@id)
  let $points := for $ref in $way/nd/@ref return $positions(string($ref))
  where count($points) = count($way/nd) and count($points) ge 2
  return <rail id="{$way/@id}" name="{string(($way/tag[@k = 'name']/@v, $way/tag[@k = 'ref']/@v, 'Main railway')[1])}">{
    $points ! <pt lat="{@lat}" lon="{@lon}"/>
  }</rail>
}</estonia>
