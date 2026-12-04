(: The checker accepts a closed XQuery map. Keep all manifest data inside
 : string literals and admit only built-in XML Schema constructor names. :)
declare function local:literal($text) {
 '"' || string-join(string-to-codepoints($text) !
    (if (.=38) then '&amp;amp;' else if (.=34) then '""' else if (.=13) then '&amp;#13;'
     else codepoints-to-string(.)), '') || '"'
};
declare function local:name($text) {
 let $eq:=starts-with($text,'Q{'),
     $uri:=if ($eq) then substring-before(substring($text,3),'}') else '',
     $name:=if ($eq) then substring-after($text,'}') else $text
 return if (contains($uri,'{') or not($name castable as xs:NCName) or normalize-space($name) ne $name) then
     error((),'Expected an unprefixed or URI-qualified name: '||$text)
   else QName($uri,$name)
};
declare function local:qname($q) {
 'QName('||local:literal(namespace-uri-from-QName($q))||','||local:literal(local-name-from-QName($q))||')'
};
let $params:=/application/stylesheet/static-param,
    $names:=$params ! local:name(string(@name))
return if (count(distinct-values($names)) ne count($names)) then error((),'Duplicate expanded static parameter name')
else 'map{'||string-join(for $p at $i in $params
 let $t:=string(($p/@as,'xs:string')[1]),$v:=string($p/@value),
     $type:=substring-after($t,'xs:')
 return if (not(matches($t,'^xs:[A-Za-z][A-Za-z0-9]*$')) or
     empty(function-lookup(QName('http://www.w3.org/2001/XMLSchema',$type),1))) then
     error((),'Unknown XML Schema atomic constructor: '||$t)
   else local:qname($names[$i])||': '||
     (if ($type='QName') then local:qname(local:name($v)) else $t||'('||local:literal($v)||')'),', ')||'}'
