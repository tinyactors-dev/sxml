declare variable $doc as document-node() external;

let $keys := $doc/article//cite/@ref ! string(.)
let $n := count($keys)
let $format := function($word) { $word || "#" || string($n) }
for $key at $i in $keys
where some $other in $keys satisfies $other eq $key
stable order by string-length($key) descending, $i descending
return try { if ($key eq "") then 1 idiv $n idiv string-length($key) else $format($key) }
       catch err:FOAR0001 { "empty" }
