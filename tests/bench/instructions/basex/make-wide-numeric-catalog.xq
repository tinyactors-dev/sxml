<catalog>{
  for $i in 1 to 24448
  return <person id="{$i}">{
    for $column in 1 to 16
    return attribute { 'data' || $column } { $i + $column },
    attribute score { ($i * 104729) mod 8191 - 4096 },
    attribute section { $i mod 7 }
  }</person>
}</catalog>
