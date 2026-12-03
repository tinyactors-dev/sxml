module namespace cite="urn:portable:citations";
declare function cite:check($article as map(*)) as array(*) {
 let $keys := $article?definitions?* ! .?key
 let $duplicates := for $d at $i in $article?definitions?*
     let $prior:=for $p at $j in $article?definitions?* where $j lt $i return $p?key
     where $d?key = $prior
     return map{"key":$d?key,"ordinal":$d?ordinal,"kind":"duplicate-definition"}
 let $missing := for $c in $article?citations?*
     where not($c?key = $keys)
     return map{"key":$c?key,"ordinal":$c?ordinal,"kind":"unresolved-citation"}
 return array {($duplicates,$missing)}
};
