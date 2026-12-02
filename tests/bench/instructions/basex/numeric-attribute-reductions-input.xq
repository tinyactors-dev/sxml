<catalog>{
  for $i in 1 to 100000
  return <person score="{$i mod 1000}" section="{$i mod 37}"/>
}</catalog>
