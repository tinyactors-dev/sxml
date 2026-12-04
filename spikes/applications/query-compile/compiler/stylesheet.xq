import module namespace s="urn:sxml:compiler:sheet" at "stylesheet.xqm";
declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare variable $entry external;
declare variable $initial external;
declare variable $frontend external;

let $root:=/*,$p:=exactly-one($root/xsl:param),$functions:=$root/xsl:function,
    $template:=if ($initial='') then $root/xsl:template[@match='/']
               else $root/xsl:template[@name][s:name(string(@name),.)=s:name($initial,$root)],
    $main:=exists($functions) or $initial!='' or $frontend='checked',
    $namespaces:=for $prefix in in-scope-prefixes($root)[not(.=('','xml'))]
       return 'declare namespace '||$prefix||'="'||replace(replace(string(namespace-uri-for-prefix($prefix,$root)),'&amp;','&amp;amp;'),'"','""')||'";',
    $body:=s:sequence($template/*)
return if (count($template) ne 1 or exists($root/* except ($p,$functions,$root/xsl:template,$root/xsl:output)) or
  ($initial='' and count($root/xsl:template) ne 1) or
  exists($root//text()[normalize-space(.) ne '']) or
  (some $n in ($root,$p,$functions,$template,$functions//*, $template//*) satisfies not(s:supported($n,$root)))) then
  error((),'Stylesheet requires instructions or static context outside the specialized profile')
else if ($main) then string-join(('declare base-uri "'||replace(replace(string(base-uri($root)),'&amp;','&amp;amp;'),'"','""')||'";',$namespaces,
    'declare variable $'||$p/@name||' as '||($p/@as,'item()*')[1]||' external;',
    for $f in $functions return
      'declare function '||$f/@name||'('||string-join(for $arg in $f/xsl:param return
        '$'||$arg/@name||' as '||($arg/@as,'item()*')[1],',')||')'||
        (if ($f/@as) then ' as '||$f/@as else '')||' {'||s:sequence($f/* except $f/xsl:param)||'};',
    $body),'&#10;')
else string-join(('module namespace stylesheet="urn:sxml:application:stylesheet";',
  $namespaces[not(starts-with(.,'declare namespace stylesheet='))],
  'declare function stylesheet:'||$entry||'($'||$p/@name||' as '||($p/@as,'item()*')[1]||') {'||$body||'};'),'&#10;')
