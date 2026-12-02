<graph>{
  for $position in 1 to 12000
  return <vertex xml:id="{'n' || $position}" next="{'n' || (($position * 1597 mod 12000) + 1)}"/>
}</graph>
