module namespace std = "urn:sxml:compiler:standard:durations";

(: Month and nanosecond totals stay exact, including when they exceed a
   binary64 integer. SXML's temporal value space has nanosecond precision. :)
declare %private function std:component($s as xs:string, $letter as xs:string) as xs:integer {
    if (contains($s,$letter)) then xs:integer(substring-before($s,$letter)) else 0
};
declare %private function std:rest($s as xs:string, $letter as xs:string) as xs:string {
    if (contains($s,$letter)) then substring-after($s,$letter) else $s
};
declare %private function std:unit($value as xs:integer, $letter as xs:string) as xs:string {
    if ($value eq 0) then '' else string($value)||$letter
};

declare function std:duration-value($kind as xs:string, $months as xs:integer,
                                    $nanos as xs:integer) as item()* {
    let $m := if ($kind eq 'dayTimeDuration') then 0 else $months,
        $n := if ($kind eq 'yearMonthDuration') then 0 else $nanos,
        $ym := abs($m), $dt := abs($n), $s := $dt idiv 1000000000,
        $fraction := $dt mod 1000000000,
        $sec := ($s mod 60) + ($fraction * 0.000000001),
        $time := std:unit(($s idiv 3600) mod 24,'H') || std:unit(($s idiv 60) mod 60,'M') ||
                 (if ($sec eq 0) then '' else string($sec)||'S'),
        $text := (if ($m lt 0 or $n lt 0) then '-P' else 'P') ||
                 (if ($m eq 0 and $n eq 0) then (if ($kind eq 'yearMonthDuration') then '0M' else 'T0S')
                  else std:unit($ym idiv 12,'Y') || std:unit($ym mod 12,'M') ||
                       std:unit($s idiv 86400,'D') || (if ($time eq '') then '' else 'T'||$time))
    return if ($ym gt 9223372036854775807 or $s gt 9223372036854775807) then 'overflow'
           else ($m,$n,$text)
};

declare function std:duration-parse($kind as xs:string, $lexical as xs:string) as item()* {
    let $text := normalize-space($lexical), $body := substring-after($text,'P'),
        $date := if (contains($body,'T')) then substring-before($body,'T') else $body,
        $time := substring-after($body,'T')
    return if ($body eq '' or ends-with($body,'T')
               or not(matches($text,'^-?P([0-9]+Y)?([0-9]+M)?([0-9]+D)?(T([0-9]+H)?([0-9]+M)?([0-9]+(\.[0-9]+)?S)?)?$'))
               or ($kind eq 'yearMonthDuration' and (contains($date,'D') or contains($body,'T')))
               or ($kind eq 'dayTimeDuration' and (contains($date,'Y') or contains($date,'M'))))
           then ()
           else let $m := std:component($date,'Y') * 12 + std:component(std:rest($date,'Y'),'M'),
                    $d := std:component(std:rest(std:rest($date,'Y'),'M'),'D'),
                    $h := std:component($time,'H'), $after := std:rest($time,'H'),
                    $min := std:component($after,'M'), $raw := substring-before(std:rest($after,'M'),'S'),
                    $whole := if ($raw eq '') then 0 else xs:integer(substring-before($raw||'.','.')),
                    $frac := xs:integer(substring(substring-after($raw,'.') || '000000000',1,9)),
                    $ticks := (((($d * 24) + $h) * 60 + $min) * 60 + $whole) * 1000000000 + $frac,
                    $sign := if (starts-with($text,'-')) then -1 else 1
                return std:duration-value($kind,$sign*$m,$sign*$ticks)
};

declare function std:duration-part($unit as xs:string, $months as xs:integer,
                                   $ticks as xs:integer) as xs:numeric {
    let $seconds := $ticks idiv 1000000000
    return switch ($unit)
        case 'years' return $months idiv 12
        case 'months' return $months mod 12
        case 'days' return $seconds idiv 86400
        case 'hours' return ($seconds idiv 3600) mod 24
        case 'minutes' return ($seconds idiv 60) mod 60
        default return ($ticks mod 60000000000) * 0.000000001
};

(: Compare integer remainders before rounding so a very small difference
   from a half cannot vanish in a decimal division result. :)
declare %private function std:nearest($num as xs:decimal, $den as xs:decimal,
                                     $even as xs:boolean) as xs:integer {
    let $a := abs($num), $b := abs($den), $q := $a idiv $b, $twice := 2 * ($a - $q * $b),
        $negative := ($num lt 0) ne ($den lt 0),
        $up := $twice gt $b or ($twice eq $b and (if ($even) then ($q mod 2) eq 1 else not($negative))),
        $magnitude := $q + (if ($up) then 1 else 0)
    return if ($negative) then -$magnitude else $magnitude
};

declare function std:duration-scale($kind as xs:string, $months as xs:integer, $ticks as xs:integer,
                                    $factor as xs:decimal, $division as xs:boolean) as item()* {
    if ($division and $factor eq 0) then 'overflow'
    else let $m := if ($division) then std:nearest($months,$factor,false())
                   else std:nearest($months*$factor,1,false()),
             $n := if ($division) then std:nearest($ticks,$factor,true())
                   else std:nearest($ticks*$factor,1,true())
         return std:duration-value($kind,$m,$n)
};

declare function std:duration-seconds($nanos as xs:integer) as xs:decimal { $nanos*0.000000001 };
declare function std:seconds-nanos($seconds as xs:decimal) as xs:integer { xs:integer($seconds*1000000000) };
