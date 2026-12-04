import module namespace s="urn:sxml:compiler:sheet" at "stylesheet.xqm";
declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare variable $entry external;
declare variable $initial external;
declare variable $frontend external;
declare variable $input external;

let $root:=/*,$p:=$root/xsl:param,$functions:=$root/xsl:function,
    $template:=if ($initial='') then $root/xsl:template[@match='/']
               else $root/xsl:template[@name][s:name(string(@name),.)=s:name($initial,$root)],
    $source:=$input='source' or ($input='auto' and empty($p) and $initial=''),
    $principal:='$Q{urn:sxml:compiler:principal-source}document',
    $main:=$source or count($p) ne 1 or exists($functions) or $initial!='' or $frontend='checked',
    $namespaces:=for $prefix in in-scope-prefixes($root)[not(.=('','xml'))]
       return 'declare namespace '||$prefix||'="'||replace(replace(string(namespace-uri-for-prefix($prefix,$root)),'&amp;','&amp;amp;'),'"','""')||'";',
    $body:=s:sequence($template/*)
return if (($input=('source','none') and exists($p)) or ($input='none' and $initial='') or count($template) ne 1 or exists($root/* except ($p,$functions,$root/xsl:template,$root/xsl:output)) or
  ($initial='' and count($root/xsl:template) ne 1) or
  exists($root//text()[normalize-space(.) ne '']) or
  (some $n in ($root,$p,$functions,$template,$functions//*, $template//*) satisfies not(s:supported($n,$root)))) then
  error((),'Stylesheet requires instructions or static context outside the specialized profile')
else if ($main) then string-join(('declare base-uri "'||replace(replace(string(base-uri($root)),'&amp;','&amp;amp;'),'"','""')||'";',$namespaces,
    if ($source) then 'declare variable '||$principal||' as document-node() external;' else (),
    for $param in $p return 'declare variable $'||$param/@name||' as '||($param/@as,'item()*')[1]||' external;',
    for $f in $functions return
      'declare function '||$f/@name||'('||string-join(for $arg in $f/xsl:param return
        '$'||$arg/@name||' as '||($arg/@as,'item()*')[1],',')||')'||
        (if ($f/@as) then ' as '||$f/@as else '')||' {'||s:sequence($f/* except $f/xsl:param)||'};',
    if ($source) then $principal||' ! ('||$body||')' else $body),'&#10;')
else string-join(('module namespace stylesheet="urn:sxml:application:stylesheet";',
  $namespaces[not(starts-with(.,'declare namespace stylesheet='))],
  'declare function stylesheet:'||$entry||'($'||$p/@name||' as '||($p/@as,'item()*')[1]||') {'||$body||'};'),'&#10;')
