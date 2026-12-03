module namespace std = "urn:sxml:compiler:standard:integer-pictures";

declare %private function std:first-digit($cp as xs:integer) as xs:integer {
    if (matches(codepoints-to-string($cp - 1),'\p{Nd}')) then std:first-digit($cp - 1) else $cp
};
declare %private function std:zero($cp as xs:integer) as xs:integer {
    if ($cp ge 48 and $cp le 57) then 48 else $cp - (($cp - std:first-digit($cp)) mod 10)
};
declare %private function std:radix($n as xs:integer,$r as xs:integer,$alphabet as xs:string) as xs:string {
    let $last := substring($alphabet,1+$n mod $r,1)
    return (if ($n lt $r) then '' else std:radix($n idiv $r,$r,$alphabet))||$last
};
declare %private function std:alpha($n as xs:integer,$a as xs:string) as xs:string {
    let $r := string-length($a)
    return (if ($n le $r) then '' else std:alpha(($n - 1) idiv $r,$a))||substring($a,1+(($n - 1) mod $r),1)
};
declare %private function std:roman-digit($n as xs:integer,$one as xs:string,$five as xs:string,$ten as xs:string) as xs:string {
    if ($n eq 9) then $one||$ten else if ($n eq 4) then $one||$five
    else (if ($n ge 5) then $five else '')||string-join(for $i in 1 to ($n mod 5) return $one)
};
declare %private function std:roman($n as xs:integer) as xs:string {
    string-join(for $i in 1 to ($n idiv 1000) return 'M')||
    std:roman-digit(($n idiv 100) mod 10,'C','D','M')||std:roman-digit(($n idiv 10) mod 10,'X','L','C')||
    std:roman-digit($n mod 10,'I','V','X')
};
declare %private function std:suffix($n as xs:integer) as xs:string {
    if (($n idiv 10) mod 10 eq 1) then 'th' else ('st','nd','rd')[$n mod 10] otherwise 'th'
};
declare %private function std:group-words($n as xs:integer) as xs:string {
    let $small := ('zero','one','two','three','four','five','six','seven','eight','nine','ten','eleven','twelve',
                   'thirteen','fourteen','fifteen','sixteen','seventeen','eighteen','nineteen'),
        $tens := ('twenty','thirty','forty','fifty','sixty','seventy','eighty','ninety')
    return if ($n lt 20) then $small[$n+1]
           else if ($n lt 100) then $tens[($n idiv 10) - 1]||(if ($n mod 10 ne 0) then '-'||$small[1+$n mod 10] else '')
           else $small[1+$n idiv 100]||' hundred'||(if ($n mod 100 ne 0) then ' and '||std:group-words($n mod 100) else '')
};
declare %private function std:word-groups($n as xs:integer,$level as xs:integer) as xs:string {
    let $scale := ('',' thousand',' million',' billion',' trillion',' quadrillion',' quintillion'),
        $prefix := if ($n ge 1000) then std:word-groups($n idiv 1000,$level+1) else '',
        $g := $n mod 1000
    return $prefix||(if ($g eq 0 and $n gt 0) then '' else
        (if ($prefix eq '') then '' else if ($level eq 0 and $g lt 100) then ' and ' else ' ')||
        std:group-words($g)||$scale[$level+1])
};
declare %private function std:ordinal($s as xs:string) as xs:string {
    let $from := ('one','two','three','five','eight','nine','twelve','y'),
        $to := ('first','second','third','fifth','eighth','ninth','twelfth','ieth'),
        $i := (for $n in 1 to count($from) where ends-with($s,$from[$n]) return $n)[1]
    return if (exists($i)) then substring($s,1,string-length($s) - string-length($from[$i]))||$to[$i]
           else $s||'th'
};
declare %private function std:words($n as xs:integer,$token as xs:string,$ordinal as xs:boolean) as xs:string {
    let $cardinal := std:word-groups($n,0), $words := if ($ordinal) then std:ordinal($cardinal) else $cardinal
    return if ($token eq 'w') then $words else if ($token eq 'W') then upper-case($words)
           else string-join(for $w in tokenize($words) return if ($w eq 'and') then $w
                            else upper-case(substring($w,1,1))||substring($w,2),' ')
};
declare %private function std:ideograph($n as xs:integer,$level as xs:integer) as xs:string {
    let $g := $n mod 10000, $s := string($g), $len := string-length($s)
    return (if ($n ge 10000) then std:ideograph($n idiv 10000,$level+1) else '') ||
        (if ($n eq 0) then '〇' else if ($g eq 0) then '' else
         string-join(for $i in 1 to $len let $digit := xs:integer(substring($s,$i,1)), $place := $len - $i
                     where $digit gt 0 return
                     (if ($digit eq 1 and $place gt 0) then '' else substring('一二三四五六七八九',$digit,1))||
                     ('','十','百','千')[$place+1])||('','万','億','兆','京')[$level+1])
};

(: Group positions are counted in digits from the right. A regular group repeats
   to the left even when the value has more digits than the picture. :)
declare %private function std:digits($n as xs:integer,$token as xs:string,$radix as xs:integer) as xs:string {
    let $cp := string-to-codepoints($token), $len := count($cp), $rad := $radix ne 0,
        $class := for $p in $cp return
           if ($p eq 35) then 1
           else if ((if ($rad) then $p = (88,120) else matches(codepoints-to-string($p),'\p{Nd}'))) then 2
           else if (matches(codepoints-to-string($p),'[\p{N}\p{L}]')) then 3 else 0,
        $required := index-of($class,2), $optional := index-of($class,1), $separators := index-of($class,0),
        $zeros := if ($rad) then 48 else distinct-values(for $i in $required return std:zero($cp[$i])),
        $invalid := empty($required) or $class = 3 or count($zeros) ne 1 or $separators = (1,$len) or
                    (some $i in $optional satisfies $i gt $required[1]) or
                    (some $i in $separators satisfies $class[$i+1] eq 0) or ($rad and $cp = 88 and $cp = 120)
    return if ($invalid) then error(xs:QName('err:FODF1310')) else
        let $alphabet := if ($cp = 88) then '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ' else '0123456789abcdefghijklmnopqrstuvwxyz',
            $raw := if ($rad) then std:radix($n,$radix,$alphabet) else string($n),
            $width := max((string-length($raw),count($required))),
            $padded := string-join(for $i in 1 to ($width - string-length($raw)) return '0') || $raw,
            $positions := for $i in $separators return count(subsequence($class,$i+1)[. gt 0]),
            $symbols := for $i in $separators return $cp[$i],
            $gap := $positions[last()], $signs := count($required)+count($optional),
            $regular := if (empty($gap)) then false() else count(distinct-values($symbols)) eq 1
                        and (every $i in 1 to ($signs - 1) satisfies (($i mod $gap eq 0) eq ($i = $positions)))
        return string-join(for $i in 1 to $width let $after := $width - $i+1,
            $at := index-of($positions,$after)[1], $digit := substring($padded,$i,1)
            return (if ($i eq 1) then '' else if ($regular and $after mod $gap eq 0) then codepoints-to-string($symbols[1])
                    else if (exists($at)) then codepoints-to-string($symbols[$at]) else '')||
                    (if ($rad or $zeros[1] eq 48) then $digit else codepoints-to-string($zeros[1]+string-to-codepoints($digit) - 48)))
};
declare %private function std:symbol($token as xs:string,$n as xs:integer) as xs:string? {
    (: Each sequence is named by its symbol for one. Its first contiguous run
       can be indexed directly; a few Unicode blocks have a separate zero or continuation. :)
    let $a := string-to-codepoints($token)
    return if (count($a) ne 1) then ()
       else if ($token eq '①' and $n eq 0) then '⓪'
       else if ($token eq '①' and $n ge 21 and $n le 50)
            then codepoints-to-string(if ($n le 35) then string-to-codepoints('㉑') + $n - 21
                                     else string-to-codepoints('㊱') + $n - 36)
       else if ($token eq '⒈' and $n eq 0) then '🄀'
       else if ($token eq '❶' and $n eq 0) then '⓿'
       else if ($token eq '❶' and $n ge 11 and $n le 20) then codepoints-to-string(string-to-codepoints('⓫') + $n - 11)
       else if ($n eq 0 and $token = ('🄂','➀','➊')) then
            (if ($token eq '🄂') then '🄁' else if ($token eq '➀') then '🄋' else '🄌')
       else let $max := if ($token = ('①','⑴','⒈')) then 20
                        else if (contains('🄂𝍠𞣇',$token)) then 9
                        else if (contains('❶⓵➀➊㈠㊀𐄇𐋡𐹠𑁒𑇡',$token)) then 10 else 0
            return if ($n ge 1 and $n le $max) then codepoints-to-string($a+$n - 1) else ()
};

declare function std:format-integer($value as xs:integer?,$picture as xs:string) as xs:string {
    std:format-integer($value,$picture,())
};
declare function std:format-integer($value as xs:integer?,$picture as xs:string,$language as xs:string?) as xs:string {
    let $semi := index-of(string-to-codepoints($picture),59)[last()],
        $token := if (exists($semi)) then substring($picture,1,$semi - 1) else $picture,
        $modifier := if (exists($semi)) then substring($picture,$semi+1) else '',
        $ordinal := starts-with($modifier,'o')
    return if (empty($value)) then '' else if ($token eq '' or not(matches($modifier,'^([co](\(.+\))?)?[at]?$','s')))
           then error(xs:QName('err:FODF1310')) else
        let $n := abs($value), $prefix := substring-before($token,'^'), $tail := substring-after($token,'^'),
            $r := if (matches($prefix,'^[1-9][0-9]?$') and matches($tail,'[xX]')) then xs:integer($prefix) else 0,
            $radix := if ($r ge 2 and $r le 36) then $r else 0,
            $digit := $radix ne 0 or matches($token,'\p{Nd}'),
            $symbol := if (not($digit)) then std:symbol($token,$n) else (),
            $alphabet := switch ($token) case 'a' return 'abcdefghijklmnopqrstuvwxyz'
                case 'A' return 'ABCDEFGHIJKLMNOPQRSTUVWXYZ' case 'α' return 'αβγδεζηθικλμνξοπρςστυφχψω'
                case 'Α' return 'ΑΒΓΔΕΖΗΘΙΚΛΜΝΞΟΠΡΣΤΥΦΧΨΩ' default return '',
            $small := $n le 18446744073709551615,
            $decimal := (if ($digit) then std:digits($n,if ($radix ne 0) then $tail else $token,$radix) else string($n)) ||
                        (if ($ordinal) then std:suffix($n) else '')
        return (if ($value lt 0) then '-' else '') ||
           (if (exists($symbol)) then $symbol else if ($alphabet ne '' and $n gt 0 and $small) then std:alpha($n,$alphabet)
            else if ($token eq '一' and $small) then std:ideograph($n,0)
            else if ($token = ('i','I') and $n ge 1 and $n le 3999) then
                    (if ($token eq 'i') then lower-case(std:roman($n)) else std:roman($n))
            else if ($token = ('w','W','Ww') and string-length(string($n)) le 21) then std:words($n,$token,$ordinal)
            else $decimal)
};
