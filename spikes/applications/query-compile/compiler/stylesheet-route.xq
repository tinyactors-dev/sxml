import module namespace s="urn:sxml:compiler:sheet" at "stylesheet.xqm";
declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare variable $mode external;
declare variable $initial external;
declare variable $settings external := 'false';
declare variable $input external := 'auto';
let $rules:=exists(/*/xsl:variable | /*/xsl:global-context-item) or ($input=('none','source') and exists(/*/xsl:param)) or $settings='true' or exists(//@use-when | //@xsl:use-when | /*/xsl:param[@static=('yes','true','1')]) or $mode!='' or exists(/*/xsl:mode | //xsl:apply-templates | //xsl:call-template | /*/xsl:import | /*/xsl:include) or count(/*/xsl:template[@match]) gt 1 or
    ($initial='' and exists(/*/xsl:template[@match ne '/'])) or not(s:sequence-profile(/*))
return if (not($rules)) then 'sequence' else
 let $name:=if ($initial!='') then $initial else $mode,
     $q:=if ($name='' or starts-with($name,'#')) then () else s:name($name,/*)
 return string-join(('rules',string(namespace-uri-from-QName($q)),if ($q instance of xs:QName) then local-name-from-QName($q) else $name),'&#10;')
