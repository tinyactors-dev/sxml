<site>{
  for $row in 1 to 50000
  return <row price="{$row mod 200}.125"><cost>{($row mod 997) div 100}</cost></row>
}</site>
