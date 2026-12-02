<rows>{
  for $row in 1 to 30000
  return <row id="{$row}" label="row {$row}">{text {("rank", $row mod 23)}}</row>
}</rows>
