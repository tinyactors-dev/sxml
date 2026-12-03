declare default collation
  "http://www.w3.org/2005/xpath-functions/collation/codepoint";
declare variable $doc as document-node() external;

let $ids := $doc/article//definition/@id ! string(.)
for $cite in $doc/article//cite
let $key := string($cite/@ref)
where not($key = $ids)
return $key
