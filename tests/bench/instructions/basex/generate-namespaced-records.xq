<records xmlns:r="urn:records" xmlns:m="urn:metrics">{
  for $i in 1 to 12000
  return <r:record id="{$i}"><r:name>Record {$i}</r:name><m:values unit="ms"><m:value>12</m:value><m:value>25</m:value></m:values></r:record>
}</records>
