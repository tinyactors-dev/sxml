module namespace std = "urn:sxml:compiler:standard:stylesheet-numbers";

declare %private function std:group($text as xs:string, $size as xs:integer, $sep as xs:string) as xs:string {
    if ($size le 0 or $sep eq '' or $size ge string-length($text)) then $text else
    let $digits := matching-segments($text,'^-?(\p{Nd}+)')[1]?groups?1,
        $length := string-length($digits?value), $start := $digits?position
    return if (empty($digits) or $length le $size) then $text else
        substring($text,1,$start - 1) ||
        string-join(for $ch at $i in characters($digits?value)
                    return (if ($i gt 1 and ($length - $i + 1) mod $size eq 0) then $sep else '') || $ch) ||
        substring($text,$start + $length)
};

declare %private function std:part($n as xs:integer, $token as xs:string, $ordinal as xs:string,
                                   $language as xs:string?, $size as xs:integer, $sep as xs:string) as xs:string {
    let $modifier := if ($ordinal = ('','no','0','false')) then '' else ';o',
        $formatted := try {format-integer($n,$token || $modifier,$language)}
                      catch err:FODF1310 {format-integer($n,'1' || $modifier,$language)}
    return if ($token eq 'Ww') then
        replace($formatted,'-([a-z])',function($m,$g){' ' || upper-case($g(1))})
        else std:group($formatted,$size,$sep)
};

declare function std:format-place-marker($numbers as xs:integer*, $format as xs:string, $separator as xs:string?,
    $group-size as xs:string?, $ordinal as xs:string?, $language as xs:string?, $letter-value as xs:string?) as xs:string {
    if ((exists($group-size) and not($group-size castable as xs:integer)) or
        (normalize-space($language) ne '' and not(matches(normalize-space($language),'^[A-Za-z]{1,8}(-[A-Za-z0-9]{1,8})*$'))) or
        (exists($letter-value) and not(normalize-space($letter-value) = ('alphabetic','traditional'))))
    then error(xs:QName('err:XTDE0030'))
    else if ($format = ('1','') and empty($group-size) and normalize-space($ordinal) = ('','no','0','false'))
         then string-join($numbers!string(.),'.')
    else let $tokens := matching-segments($format,'[\p{L}\p{N}]+'), $count := count($tokens),
             $start := if ($count) then substring($format,1,$tokens[1]?position - 1) else $format,
             $end := if ($count) then substring($format,$tokens[last()]?position + string-length($tokens[last()]?substring)) else $format,
             $size := if (exists($separator) and exists($group-size)) then xs:integer($group-size) else 0
         return $start || string-join(for $n at $i in $numbers let $j := min(($i,$count)), $t := $tokens[$j]
             let $gap := if ($i eq 1) then '' else if ($j le 1) then '.' else
                 let $previous := $tokens[$j - 1], $p := $previous?position + string-length($previous?substring)
                 return substring($format,$p,$t?position - $p)
             return $gap || std:part($n,($t?substring,'1')[1],normalize-space($ordinal),$language,$size,string($separator))) || $end
};
