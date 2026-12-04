import module namespace s="urn:sxml:compiler:sheet" at "stylesheet.xqm";
declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare variable $mode external;
let $rules:=$mode!='' or exists(/*/xsl:mode | //xsl:apply-templates) or count(/*/xsl:template[@match]) gt 1
return if (not($rules)) then 'sequence' else
 let $q:=if ($mode='' or starts-with($mode,'#')) then () else s:name($mode,/*)
 return string-join(('rules',string(namespace-uri-from-QName($q)),if ($q instance of xs:QName) then local-name-from-QName($q) else $mode),'&#10;')
