module namespace s="urn:sxml:compiler:sheet";
declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare function s:sequence($ns as element()*) as xs:string {
 let $n:=$ns[1],$rest:=tail($ns)
 return if (empty($n)) then '()'
 else if ($n/self::xsl:variable and $n/@select and empty($n/*)) then
   'let $'||$n/@name||' := ('||$n/@select||') return ('||s:sequence($rest)||')'
 else let $head:=typeswitch($n)
     case element(xsl:sequence) return string($n/@select)
     case element(xsl:for-each) return '('||$n/@select||') ! ('||s:sequence($n/*)||')'
     case element(xsl:choose) return
       string-join((for $w in $n/xsl:when return 'if ('||$w/@test||') then ('||s:sequence($w/*)||') else ',
          '('||s:sequence($n/xsl:otherwise/*)||')'),'')
     default return error((),'Unsupported stylesheet instruction: '||name($n))
   return '('||$head||')'||(if (exists($rest)) then ',('||s:sequence($rest)||')' else '')
};
