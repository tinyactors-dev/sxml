module namespace s="urn:sxml:compiler:sheet";
declare namespace xsl="http://www.w3.org/1999/XSL/Transform";
declare function s:sequence($ns as element()*) as xs:string {
 let $n:=$ns[1],$rest:=tail($ns)
 return if (empty($n)) then '()'
 else if ($n/self::xsl:variable and $n/@select and empty($n/*)) then
   'let $'||$n/@name||' := ('||$n/@select||') return ('||s:sequence($rest)||')'
 else let $head:=typeswitch($n)
     case element(xsl:sequence) return string($n/@select)
     case element(xsl:if) return 'if ('||$n/@test||') then ('||s:sequence($n/*)||') else ()'
     case element(xsl:for-each) return '('||$n/@select||') ! ('||s:sequence($n/*)||')'
     case element(xsl:choose) return
       string-join((for $w in $n/xsl:when return 'if ('||$w/@test||') then ('||s:sequence($w/*)||') else ',
          '('||s:sequence($n/xsl:otherwise/*)||')'),'')
     default return error((),'Unsupported stylesheet instruction: '||name($n))
   return '('||$head||')'||(if (exists($rest)) then ',('||s:sequence($rest)||')' else '')
};

declare function s:name($lexical as xs:string,$node as element()) as xs:QName {
 if (starts-with($lexical,'Q{')) then QName(substring-before(substring($lexical,3),'}'),substring-after($lexical,'}'))
 else if (contains($lexical,':')) then resolve-QName($lexical,$node)
 else QName('',$lexical)
};

(: The generated query shares the stylesheet's root namespace context. :)
declare function s:supported($n,$root) {
 let $attrs:=switch(local-name($n))
   case 'stylesheet' case 'transform' return ('version','exclude-result-prefixes')
   case 'function' return ('name','as')
   case 'template' return ('name','match')
   case 'param' return ('name','as','required')
   case 'variable' return ('name','select')
   case 'if' case 'when' return 'test'
   case 'for-each' case 'sequence' return 'select'
   case 'choose' case 'otherwise' return ()
   default return '#unsupported',
   $scope:=in-scope-prefixes($n)[. ne '']
 return namespace-uri($n)='http://www.w3.org/1999/XSL/Transform' and not($attrs='#unsupported')
   and (every $a in $n/@* satisfies namespace-uri($a)='' and local-name($a)=$attrs)
   and (every $p in $scope satisfies namespace-uri-for-prefix($p,$n)=namespace-uri-for-prefix($p,$root))
   and not($n/self::xsl:variable and (not($n/@select) or $n/*))
   and not($n/self::xsl:param and $n/*)
   and not($n/self::xsl:sequence and (not($n/@select) or $n/*))
};

declare function s:sequence-profile($root) {
 empty($root//text()[normalize-space(.) ne '']) and
 (every $n in ($root,$root//*[not(self::xsl:output)]) satisfies s:supported($n,$root))
};
