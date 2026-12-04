module namespace std = "urn:sxml:compiler:standard:element-plans";

declare %private function std:key($n as node()) as xs:string {
    let $uri := string(namespace-uri($n))
    return (if ($uri ne '') then 'Q{'||$uri||'}' else '')||local-name($n)
};

(: F&O 4.0 §14.6.3. Numeric inference uses lexical evidence. An identifier
   with leading zeros must survive conversion without losing digits. :)
declare %private function std:data-type($values as xs:string*) as xs:string? {
    let $s := $values ! normalize-space(.)
    return if (empty($s)) then ()
        else if (every $v in $s satisfies matches($v,'^[+-]?[0-9]+$')) then
            if (some $v in $s satisfies matches($v,'^[+-]?0[0-9]')) then () else 'integer'
        else if (every $v in $s satisfies matches($v,'^[+-]?([0-9]+(\.[0-9]*)?|\.[0-9]+)$')) then 'decimal'
        else if (every $v in $s satisfies matches($v,'^[+-]?([0-9]+(\.[0-9]*)?|\.[0-9]+)([eE][+-]?[0-9]+)?$')) then 'double'
        else if (every $v in $s satisfies $v = ('true','false','1','0')) then 'boolean'
        else ()
};

declare %private function std:element-rule($group as element()+) as map(*) {
    let $elements := $group[not(normalize-space(@xsi:nil) = ('true','1'))],
        $attrs := $elements/@*[namespace-uri(.) ne 'http://www.w3.org/2001/XMLSchema-instance'],
        $suffix := if (exists($attrs)) then '-plus' else '',
        $children := $elements/*,
        $text := $elements/text(),
        $names := distinct-values($children ! std:key(.)),
        $layout := if (empty($elements)) then 'mixed'
            else if (empty($children)) then (if (exists($text)) then 'simple' else 'empty')||$suffix
            else if (exists($text[normalize-space(.) ne ''])) then 'mixed'
            else if (count($names) eq 1 and exists($elements/*[2])) then 'list'||$suffix
            else if (some $e in $elements satisfies count($e/*) ne count(distinct-values($e/* ! std:key(.))))
                 then 'sequence'
            else 'record'
    return {'layout':$layout,'child':$names[starts-with($layout,'list')],
            'type':if (starts-with($layout,'simple')) then std:data-type($elements ! string(.)) else ()}
};

declare function std:element-to-map-plan($input as node()*) as map(*) {
    if (some $n in $input satisfies not($n instance of (element() | document-node()))) then
        error(xs:QName('err:XPTY0004'))
    else let $elements := $input/descendant-or-self::*,
             $attributes := $elements/@*[namespace-uri(.) ne 'http://www.w3.org/2001/XMLSchema-instance']
         return map:merge((
             for $e in $elements group by $key := std:key($e)
             return map:entry($key,std:element-rule($e)),
             for $a in $attributes group by $key := std:key($a)
             let $type := std:data-type($a ! string(.)) where exists($type)
             return map:entry('@'||$key,{'type':$type})
         ))
};
