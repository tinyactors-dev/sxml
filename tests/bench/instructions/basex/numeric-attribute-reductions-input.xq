declare variable $rows external := 100000;
<catalog>{
  for $i in 1 to xs:integer($rows)
  return <person score="{$i mod 1000}" section="{$i mod 37}"/>
}</catalog>
