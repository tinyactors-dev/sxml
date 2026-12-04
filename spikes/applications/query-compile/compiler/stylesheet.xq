import module namespace s="urn:sxml:compiler:sheet" at "stylesheet.xqm";
declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare variable $entry external;
let $root:=/*,$template:=$root/xsl:template[@match='/'],$p:=exactly-one($root/xsl:param)
return if (count($template) ne 1 or exists($root/* except ($p,$template,$root/xsl:output)) or
  exists($root//text()[normalize-space(.) ne '']) or exists($template/@* except $template/@match) or
  exists($root//@*[namespace-uri(.)='http://www.w3.org/XML/1998/namespace'])) then
  error((),'Stylesheet needs checked semantic lowering')
else string-join(('module namespace stylesheet="urn:sxml:application:stylesheet";',
  for $prefix in in-scope-prefixes($root)[not(.=('','xml','stylesheet'))]
  return 'declare namespace '||$prefix||'="'||replace(string(namespace-uri-for-prefix($prefix,$root)),'"','""')||'";',
  'declare function stylesheet:'||$entry||'($'||$p/@name||' as '||$p/@as||') {'||s:sequence($template/*)||'};'),'&#10;')
