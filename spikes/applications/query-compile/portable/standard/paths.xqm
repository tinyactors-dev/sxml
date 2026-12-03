module namespace std = "urn:sxml:compiler:standard:paths";

declare %private function std:quoted($s as xs:string) as xs:string {
    '"' || codepoints-to-string(for $c in string-to-codepoints($s) return if ($c eq 34) then (34,34) else $c) || '"'
};
declare %private function std:json-step($n as node()) as xs:string {
    let $k := jkey($n), $s := string($k)
    return typeswitch ($k)
        case xs:QName return '#Q{'||namespace-uri-from-QName($k)||'}'||local-name-from-QName($k)
        case xs:boolean return $s||'()'
        case xs:numeric return $s
        case xs:string | xs:untypedAtomic | xs:anyURI return
             if ($s castable as xs:NCName and normalize-space($s) eq $s) then $s else std:quoted($s)
        default return 'child::{'||type-of($k)||'('||std:quoted($s)||')}'
};
declare %private function std:expanded($uri as xs:string,$local as xs:string,$ns as map(*)?,$attribute as xs:boolean) as xs:string {
    let $prefixes := if (empty($ns)) then () else
           for $k in map:keys($ns) let $v := $ns($k)
           where ($k instance of xs:string or $k instance of xs:anyURI or $k instance of xs:untypedAtomic) and
                 ($v instance of xs:string or $v instance of xs:anyURI or $v instance of xs:untypedAtomic)
                 and string($v) eq $uri
           return string($k),
        $p := $prefixes[. ne ''][1]
    return if ($uri eq '' and $attribute) then $local
           else if (exists($p)) then $p||':'||$local
           else if (not($attribute) and $prefixes = '') then $local
           else if (exists($ns) and $uri eq '' and not(map:contains($ns,''))) then $local
           else 'Q{'||$uri||'}'||$local
};
declare %private function std:fn-name($name as xs:string,$lex as xs:boolean,$ns as map(*)?) as xs:string {
    (if ($lex) then 'fn:'||$name else std:expanded('http://www.w3.org/2005/xpath-functions',$name,$ns,false()))||'()'
};
declare %private function std:xml-step($n as node(),$lex as xs:boolean,$ns as map(*)?,$indexes as xs:boolean) as xs:string {
    let $name := local-name($n), $attribute := $n instance of attribute(),
        $label := if ($attribute or $n instance of element()) then (if ($attribute) then '@' else '')||
                 (if ($lex) then name($n) else std:expanded(string(namespace-uri($n)),$name,$ns,$attribute))
                else typeswitch ($n)
                  case text() return 'text()'
                  case comment() return 'comment()'
                  case processing-instruction() return 'processing-instruction('||$name||')'
                  default return 'namespace::'||(if ($name ne '') then $name else '*['||std:fn-name('local-name',$lex,$ns)||'=""]')
    return if (not($indexes) or $attribute or $n instance of namespace-node()) then $label else
        let $position := 1+count(
             typeswitch ($n)
             case element() return $n/preceding-sibling::*[node-name(.) eq node-name($n)]
             case text() return $n/preceding-sibling::text()
             case comment() return $n/preceding-sibling::comment()
             default return $n/preceding-sibling::processing-instruction()[local-name(.) eq $name])
        return $label||'['||$position||']'
};
declare %private function std:parts($n as node(),$origin as node()?,$lex as xs:boolean,$ns as map(*)?,$indexes as xs:boolean) as xs:string* {
    if ($n is $origin) then () else
    let $parent := $n/..
    return if (empty($parent)) then
               (if (exists($origin)) then error(xs:QName('err:FOPA0001'))
                else if ($n instance of document-node() or $n instance of jnode()) then ''
                else std:fn-name('root',$lex,$ns))
           else (std:parts($parent,$origin,$lex,$ns,$indexes),
                 if ($n instance of jnode()) then std:json-step($n) else std:xml-step($n,$lex,$ns,$indexes))
};
declare function std:path($node as node()?) as xs:string? {std:path($node,())};
declare function std:path($node as node()?,$options as map(*)?) as xs:string? {
    if (empty($node)) then () else if ($node is $options?origin) then error(xs:QName('err:FOPA0001')) else
    let $lex := if (exists($options) and map:contains($options,'lexical')) then $options?lexical treat as xs:boolean else false(),
        $indexes := if (exists($options) and map:contains($options,'indexes')) then $options?indexes treat as xs:boolean else true(),
        $parts := std:parts($node,$options?origin,$lex,$options?namespaces,$indexes)
    return if (count($parts) eq 1 and $parts[1] eq '') then '/' else string-join($parts,'/')
};
