(: Evaluate one call against the keys defined in previous calls. :)
declare variable $case external;
let $d := json-doc($case)
let $seen := $d?previous?*
let $items := $d?items?*
return serialize(array {
  for $item at $i in $items
  let $known := $item?key = $seen
  let $duplicate := $d?method = "define" and ($known or $item?key = subsequence($items,1,$i - 1)?key)
  where $duplicate or ($d?method = "resolve" and not($known))
  return map{"key":$item?key, "ordinal":$item?ordinal,
             "kind":if ($duplicate) then "duplicate-definition" else "unresolved-citation"}
},map{"method":"json"})
