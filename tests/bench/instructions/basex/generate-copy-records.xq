let $source := <records>{
  for $i in 1 to 12000
  return <record id="{$i}"><name>Record {$i}</name><values><value unit="ms">12</value><value unit="ms">25</value></values></record>
}</records>
return <report>{$source/record}</report>
