declare default collation
  "http://www.w3.org/2005/xpath-functions/collation/codepoint";
declare variable $doc as document-node() external;

let $ids := distinct-values($doc/article//definition/@id ! string(.))
for $cite in $doc/article//cite[@ref]
let $key := normalize-space(string($cite/@ref))
where not($key = $ids)
order by $key
return $key
