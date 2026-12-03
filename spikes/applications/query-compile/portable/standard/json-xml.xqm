module namespace std = "urn:sxml:compiler:standard:json-xml";

declare %private function std:invalid() { error(xs:QName('err:FOJS0006')) };
declare %private function std:plain($text as xs:string,$solidus as xs:boolean) as xs:string {
    string-join(for $c in string-to-codepoints($text)
        return switch ($c)
            case 34 return '\"' case 92 return '\\' case 8 return '\b' case 9 return '\t' case 10 return '\n'
            case 12 return '\f' case 13 return '\r' case 47 return (if ($solidus) then '\/' else '/')
            default return if ($c le 31 or ($c ge 127 and $c le 159)) then
                 '\u00'||substring('0123456789ABCDEF',1+$c idiv 16,1)||substring('0123456789ABCDEF',1+$c mod 16,1)
                 else codepoints-to-string($c))
};
declare %private function std:escaped($text as xs:string,$solidus as xs:boolean) as xs:string {
    if (not(contains($text,'\'))) then std:plain($text,$solidus)
    else let $chunks := array{tokenize($text,'\\')}, $size := array:size($chunks),
             (: Consecutive backslashes form pairs, followed by at most one escape.
                Keep their run boundaries so large strings use iteration. :)
             $ends := array{1,for $i in 2 to $size where $i eq $size or $chunks($i) ne '' return $i}
         return string-join(for $j in 1 to array:size($ends)
             let $at := $ends($j), $rest := $chunks($at)
             return if ($j eq 1) then std:plain($rest,$solidus)
             else let $run := $at - $ends($j - 1), $ch := substring($rest,1,1),
                      $pairs := string-join(for $i in 1 to ($run idiv 2) return '\\'),
                      $n := if ($ch eq 'u' and matches(substring($rest,2,4),'^[0-9A-Fa-f]{4}$')) then 5
                            else if ($ch ne '' and contains('"/bfnrt',$ch)) then 1 else 0
                  return $pairs||(if ($run mod 2 eq 0) then std:plain($rest,$solidus)
                                  else if ($n eq 0) then error(xs:QName('err:FOJS0007'))
                                  else '\'||substring($rest,1,$n)||std:plain(substring($rest,$n+1),$solidus)))
};
declare %private function std:quote($s as xs:string,$escaped as xs:boolean,$solidus as xs:boolean) as xs:string {
    '"' || (if ($escaped) then std:escaped($s,$solidus) else std:plain($s,$solidus)) || '"'
};
declare %private function std:number($s as xs:string) as xs:string {
    if (not(matches($s,'^[+\-]?([0-9]+(\.[0-9]*)?|\.[0-9]+)([eE][+\-]?[0-9]+)?$'))) then std:invalid()
    else let $unsigned := if (substring($s,1,1) = ('+','-')) then substring($s,2) else $s,
             $mark := (index-of(string-to-codepoints($unsigned),69),index-of(string-to-codepoints($unsigned),101))[1],
             $mantissa := if (exists($mark)) then substring($unsigned,1,$mark - 1) else $unsigned,
             $whole := substring-before($mantissa||'.','.'),
             $first := (for $p in 1 to string-length($whole) where substring($whole,$p,1) ne '0' return $p)[1],
             $fraction := substring-after($mantissa,'.')
         return (if (starts-with($s,'-')) then '-' else '')||
             (if (empty($first)) then '0' else substring($whole,$first))||
             (if (contains($mantissa,'.')) then '.'||(if ($fraction eq '') then '0' else $fraction) else '')||
             (if (exists($mark)) then substring($unsigned,$mark) else '')
};
declare %private function std:flag($value as attribute()?) as xs:boolean {
    if (empty($value)) then false() else if (string($value) castable as xs:boolean) then xs:boolean(string($value))
    else std:invalid()
};
declare %private function std:line($pretty as xs:boolean,$level as xs:integer) as xs:string {
    if ($pretty) then codepoints-to-string(10)||string-join(for $p in 1 to $level return '  ') else ''
};
declare %private function std:write($e as element(),$place as xs:string,$level as xs:integer,
        $solidus as xs:boolean,$pretty as xs:boolean) as xs:string {
    let $ns := 'http://www.w3.org/2005/xpath-functions', $kind := local-name($e),
        $attrs := $e/@*[namespace-uri(.) = ('',$ns)], $key := $e/@key, $raw-key := $e/@escaped-key,
        $raw := $e/@escaped, $children := $e/*, $s := string($e), $token := normalize-space($s)
    return if (namespace-uri($e) ne $ns or not($kind = ('string','number','boolean','null','array','map'))
               or exists($attrs except ($key,$raw-key,$raw)) or (exists($raw) and $kind ne 'string')
               or (exists($raw) and not(string($raw) castable as xs:boolean))
               or (exists($raw-key) and not(string($raw-key) castable as xs:boolean))
               or ($place eq 'map' and empty($key)) or ($place eq 'array' and exists(($key,$raw-key)))) then std:invalid()
           else let $prefix := if ($place eq 'map') then std:quote(string($key),std:flag($raw-key),$solidus)||
                                               (if ($pretty) then ': ' else ':') else '',
                    $body := if ($kind = ('map','array')) then
                         if (exists($e/text()[normalize-space(.) ne ''])) then std:invalid()
                         else let $object := $kind eq 'map',
                                  $escaped-keys := $object and exists($children/@escaped-key[normalize-space(.) = ('1','true')]),
                                  $keys := if (not($object)) then () else
                                      for $k in $children/@key return
                                        if ($escaped-keys) then parse-json(std:quote(string($k),std:flag($k/../@escaped-key),false()),{'escape':true()})
                                        else string($k),
                                  $items := for $c in $children return std:line($pretty,$level+1)||std:write($c,$kind,$level+1,$solidus,$pretty)
                              return if ($object and count(distinct-values($keys)) ne count($keys)) then std:invalid()
                                     else (if ($object) then '{' else '[')||string-join($items,',')||
                                        (if (exists($children)) then std:line($pretty,$level) else '')||(if ($object) then '}' else ']')
                    else if (exists($children)) then std:invalid()
                    else switch ($kind)
                         case 'string' return std:quote($s,std:flag($raw),$solidus)
                         case 'number' return std:number($token)
                         case 'boolean' return if ($token castable as xs:boolean) then string(xs:boolean($token)) else std:invalid()
                         default return if ($token eq '') then 'null' else std:invalid()
                return $prefix||$body
};
declare %private function std:boolean-option($value as xs:boolean) as xs:boolean { $value };
declare %private function std:known-option($key as xs:anyAtomicType) as xs:boolean {
    typeswitch ($key)
    case xs:QName return string(namespace-uri-from-QName($key)) ne ''
    case xs:string | xs:untypedAtomic | xs:anyURI return string($key) = ('indent','escape-solidus')
    default return false()
};
declare function std:xml-to-json($node as node()?) as xs:string? { std:xml-to-json($node,()) };
declare function std:xml-to-json($node as node()?,$options as map(*)?) as xs:string? {
    if (empty($node)) then ()
    else if (some $key in (if (exists($options)) then map:keys($options) else ())
             satisfies not(std:known-option($key))) then error(xs:QName('err:XPTY0004')) else
    let $root := if ($node instance of document-node() and empty($node/text()) and count($node/*) eq 1) then $node/*
                 else if ($node instance of element()) then $node else std:invalid(),
        $solidus := if (exists($options) and map:contains($options,'escape-solidus')) then std:boolean-option($options?escape-solidus) else true(),
        $pretty := if (exists($options) and map:contains($options,'indent')) then std:boolean-option($options?indent) else false()
    return std:write($root,'root',0,$solidus,$pretty)
};

declare %private function std:json-element($node as array(*),$key as xs:string?,$escape as xs:boolean) as element() {
    let $kind := $node?1, $body := $node?2
    return element {QName('http://www.w3.org/2005/xpath-functions',$kind)} {
        if (exists($key)) then (attribute key {$key},
            if ($escape and contains($key,'\')) then attribute escaped-key {'true'} else ()) else (),
        if ($kind eq 'map') then for $entry in $body?* return std:json-element($entry?2,$entry?1,$escape)
        else if ($kind eq 'array') then for $item in $body?* return std:json-element($item,(),$escape)
        else (if ($kind eq 'string' and $escape and contains($body,'\')) then attribute escaped {'true'} else (),
              $body)
    }
};
declare function std:json-document($root as array(*),$escape as xs:boolean) as document-node() {
    document {std:json-element($root,(),$escape)}
};
