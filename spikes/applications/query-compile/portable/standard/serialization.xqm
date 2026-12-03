module namespace std = "urn:sxml:compiler:standard:serialization";
import module namespace json = "urn:sxml:compiler:standard:json-strings" at "json-strings.xqm";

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

declare %private function std:flag($value as item()*,$default as xs:boolean) as xs:boolean {
    if (empty($value)) then $default
    else if ($value instance of xs:boolean) then $value
    else if ($value instance of xs:untypedAtomic and normalize-space(string($value[1])) = ('true','1','false','0'))
         then xs:boolean($value)
    else error(xs:QName('err:XPTY0004'))
};

declare %private function std:quoted($value as xs:string,$solidus as xs:boolean) as xs:string {
    '"'||json:escape($value,$solidus)||'"'
};

declare %private function std:json($v as item()*,$solidus as xs:boolean,$duplicates as xs:boolean,
                                   $indent as xs:boolean,$level as xs:integer) as xs:string {
    if (empty($v)) then 'null'
    else if (count($v) gt 1) then error(xs:QName('err:SERE0023'))
    else typeswitch ($v)
    case jnode() return std:json(jvalue($v),$solidus,$duplicates,$indent,$level)
    case map(*) | array(*) return
        let $object := $v instance of map(*),
            $keys := if ($object) then map:keys($v) else (),
            $break := if ($indent) then codepoints-to-string(10)||string-join(for $i in 1 to $level return '  ') else '',
            $entry := if ($indent) then $break||'  ' else '',
            $pairs := if ($object) then
                (if (not($duplicates) and count(distinct-values($keys ! string(.))) lt count($keys))
                 then error(xs:QName('err:SERE0022'))
                 else for $k in $keys return std:quoted(string($k),$solidus)||
                          (if ($indent) then ': ' else ':')||std:json($v($k),$solidus,$duplicates,$indent,$level+1))
                else for $i in 1 to array:size($v) return std:json($v($i),$solidus,$duplicates,$indent,$level+1)
        return (if ($object) then '{' else '[')||
               (if (empty($pairs)) then '' else $entry||string-join($pairs,','||$entry)||$break)||
               (if ($object) then '}' else ']')
    case node() return std:quoted(std:node($v,{}),$solidus)
    case xs:float | xs:double return
        let $d := xs:double($v)
        return if ($d ne $d) then 'null' else if ($d eq xs:double('INF')) then '1e9999'
               else if ($d eq xs:double('-INF')) then '-1e9999' else string($d)
    case xs:boolean | xs:decimal return string($v)
    case xs:QName return if ($v eq xs:QName('fn:null')) then 'null' else std:quoted(string($v),$solidus)
    case xs:anyAtomicType return std:quoted(string($v),$solidus)
    default return error(xs:QName('err:SERE0021'))
};

declare function std:serialize-json($input as item()*,$options as map(*)) as xs:string {
    let $lines := std:flag($options?json-lines,false()),
        $solidus := std:flag($options?escape-solidus,true()),
        $duplicates := std:flag($options?allow-duplicate-names,false()),
        $indent := std:flag($options?indent,false())
    return if ($lines) then string-join(for $v in $input return std:json($v,$solidus,$duplicates,false(),0),codepoints-to-string(10))
           else std:json($input,$solidus,$duplicates,$indent,0)
};
