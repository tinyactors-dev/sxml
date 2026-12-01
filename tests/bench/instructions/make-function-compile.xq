declare variable $count as xs:integer external := 4096;
string-join((
  for $i in 1 to $count
  return 'declare function local:f' || $i || '($x) { $x + ' || $i || ' };',
  'sum((' || string-join(for $i in 1 to $count return 'local:f' || $i || '(1)', ', ') || '))'
), codepoints-to-string(10))
