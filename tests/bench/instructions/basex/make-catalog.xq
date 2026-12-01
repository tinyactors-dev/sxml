declare option output:method "xml";
<site><people>{
  for $copy in 1 to 32
  for $person in /site/people/person
  let $id := if ($copy eq 32) then string($person/@id)
             else concat($person/@id, "-", $copy)
  return <person id="{$id}">{$person/name}</person>
}</people></site>
