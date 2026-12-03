module namespace std = "urn:sxml:compiler:standard:strings";

declare %private function std:padding($pattern as xs:string, $size as xs:integer) as xs:string {
    let $width := string-length($pattern)
    return string-join(replicate($pattern, $size idiv $width))
        || substring($pattern, 1, $size mod $width)
};

declare %private function std:known-option($key as xs:anyAtomicType, $names as xs:string*) as xs:boolean {
    typeswitch ($key)
      case xs:QName return namespace-uri-from-QName($key) ne ''
      case xs:string | xs:untypedAtomic | xs:anyURI return string($key) = $names
      default return false()
};

declare %private function std:option-text($value as xs:string) as xs:string { $value };

declare function std:pad-string($value as xs:anyAtomicType?, $length as xs:integer) as xs:string {
    std:pad-string($value, $length, map{})
};

declare function std:pad-string($value as xs:anyAtomicType?, $length as xs:integer,
                                $options as map(*)?) as xs:string {
    let $o := ($options, map{})[1],
        $side as xs:string := if (map:contains($o, 'side')) then std:option-text($o?side) else 'end',
        $pattern as xs:string := if (map:contains($o, 'padding')) then std:option-text($o?padding) else ' ',
        $text := string($value),
        $needed := max((0, $length - string-length($text)))
    return
        if (some $key in map:keys($o) satisfies not(std:known-option($key, ('side','padding'))))
        then error(xs:QName('err:XPTY0004'))
        else if (not($side = ('start','end','both'))) then error(xs:QName('err:XPTY0004'))
        else if ($pattern eq '') then error(xs:QName('err:FORG0001'))
        else let $left := if ($side eq 'start') then $needed
                          else if ($side eq 'both') then $needed idiv 2 else 0
             return std:padding($pattern, $left) || $text || std:padding($pattern, $needed - $left)
};

declare function std:trim-space($value as xs:anyAtomicType?) as xs:string {
    std:trim-space($value, map{})
};

declare function std:trim-space($value as xs:anyAtomicType?, $options as map(*)?) as xs:string {
    let $o := ($options, map{})[1],
        $side := if (map:contains($o, 'side')) then std:option-text($o?side) else 'both',
        $text := string($value)
    return
        if ((some $key in map:keys($o) satisfies not(std:known-option($key, 'side')))
            or not($side = ('start','end','both'))) then error(xs:QName('err:XPTY0004'))
        else let $length := string-length($text),
                 $content := for $cp at $i in string-to-codepoints($text)
                             where not($cp = (9,10,13,32)) return $i,
                 $start := if ($side eq 'end') then 1 else (head($content), $length + 1)[1],
                 $end := if ($side eq 'start') then $length else (foot($content), 0)[1]
             return substring($text, $start, $end - $start + 1)
};
