<catalog>{
  for $i in 1 to 24448
  return <person id="{$i}" score="{($i * 104729) mod 8191 - 4096}" section="{$i mod 7}"/>
}</catalog>
