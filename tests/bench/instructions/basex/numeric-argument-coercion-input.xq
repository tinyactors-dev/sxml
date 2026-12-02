<catalog>{
  for $index in 1 to 50000
  return <row price="{($index mod 2000) div 100}" units="{$index mod 37}"/>
}</catalog>
