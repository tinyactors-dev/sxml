<site>{
  for $group in 1 to 1900
  return <group>{
    for $offset in 1 to 12
    return <segment><row flag="{if ($offset mod 5 = 0) then "wait" else "ready"}"/></segment>
  }</group>
}</site>
