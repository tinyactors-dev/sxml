module namespace std = "urn:sxml:compiler:standard:serialization";

declare %private function std:reference($cp as xs:integer) as xs:string {
    let $digits := '0123456789ABCDEF'
    return if ($cp eq 8232) then '&amp;#x2028;'
           else '&amp;#x'||substring($digits,1+$cp idiv 16,1)||substring($digits,1+$cp mod 16,1)||';'
};

declare %private function std:escape($value as xs:string,$attribute as xs:boolean) as xs:string {
    string-join(for $cp in string-to-codepoints($value) return
        switch ($cp)
          case 38 return '&amp;amp;'
          case 60 return '&amp;lt;'
          case 62 return (if ($attribute) then '>' else '&amp;gt;')
          case 34 return (if ($attribute) then '&amp;quot;' else '"')
          case 13 return '&amp;#xD;'
          case 9 return (if ($attribute) then '&amp;#x9;' else codepoints-to-string(9))
          case 10 return (if ($attribute) then '&amp;#xA;' else codepoints-to-string(10))
          default return if ($cp lt 32) then error(xs:QName('err:SERE0006'))
                         else if (($cp ge 127 and $cp le 159) or $cp eq 8232) then std:reference($cp)
                         else codepoints-to-string($cp))
};

declare %private function std:leaves($input as item()*) as item()* {
    for $v in $input return typeswitch ($v)
       case array(*) return std:leaves($v?*)
       case jnode() return std:leaves(jvalue($v))
       case attribute() | namespace-node() | function(*) return error(xs:QName('err:SENR0001'))
       default return $v
};

declare %private function std:node($n as node(),$parent as map(*)) as xs:string {
    typeswitch ($n)
    case document-node() return string-join(for $child in $n/node() return std:node($child,{}))
    case element() return
        let $scope := in-scope-namespaces($n),
            $bindings := for $p in map:keys($scope)
                         where $p ne 'xml' and (not(map:contains($parent,$p)) or $parent($p) ne $scope($p))
                         return ' xmlns'||(if ($p ne '') then ':'||$p else '')||'="'||std:escape(string($scope($p)),true())||'"',
            $undeclare := if (map:contains($parent,'') and not(map:contains($scope,''))) then ' xmlns=""' else '',
            $attrs := for $a in $n/@* return ' '||name($a)||'="'||std:escape(string($a),true())||'"',
            $start := '&lt;'||name($n)||string-join($bindings)||$undeclare||string-join($attrs),
            $children := $n/node()
        return if (empty($children)) then $start||'/>'
               else $start||'>'||string-join(for $child in $children return std:node($child,$scope))||
                    '&lt;/'||name($n)||'>'
    case text() return std:escape(string($n),false())
    case comment() return '&lt;!--'||string($n)||'-->'
    case processing-instruction() return '&lt;?'||name($n)||(if (string($n) ne '') then ' '||string($n) else '')||'?>'
    default return error(xs:QName('err:SENR0001'))
};

declare %private function std:write($input as item()*,$text as xs:boolean,$separator as xs:string?) as xs:string {
    let $items := array{std:leaves($input)}
    return string-join(for $i in 1 to array:size($items)
        let $v := $items($i), $atomic := $v instance of xs:anyAtomicType,
            $before := if ($i eq 1) then '' else if (exists($separator)) then
                           (if ($text) then $separator else std:escape($separator,false()))
                       else if ($atomic and $items($i - 1) instance of xs:anyAtomicType) then ' ' else ''
        return $before||(if ($text) then
               (if ($v instance of comment() or $v instance of processing-instruction()) then '' else string($v))
               else if ($atomic) then std:escape(string($v),false()) else std:node($v,{})))
};

declare function std:serialize($input as item()*) as xs:string {
    std:write($input,false(),())
};

declare function std:serialize-profile($input as item()*,$options as map(*)?) as xs:string {
    let $method := $options?method, $separator := $options?item-separator
    return std:write($input,$method = 'text',
        if (empty($separator)) then ()
        else if ($separator instance of xs:string or $separator instance of xs:untypedAtomic or $separator instance of xs:anyURI)
             then string($separator)
        else error(xs:QName('err:XPTY0004')))
};
