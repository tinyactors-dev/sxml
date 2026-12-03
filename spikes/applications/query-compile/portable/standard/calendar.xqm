module namespace std = "urn:sxml:compiler:standard:calendar";

declare %private function std:floor-div($x as xs:integer,$d as xs:integer) as xs:integer {
    ($x idiv $d) - (if ($x mod $d lt 0) then 1 else 0)
};
declare function std:days($y as xs:integer,$m as xs:integer) as xs:integer {
    if ($m eq 2) then (if ($y mod 4 eq 0 and ($y mod 100 ne 0 or $y mod 400 eq 0)) then 29 else 28)
    else if ($m = (4,6,9,11)) then 30 else 31
};
declare %private function std:digits($n as xs:integer,$width as xs:integer) as xs:string {
    let $s := string(abs($n))
    return substring('0000',1,$width - string-length($s)) || $s
};
declare %private function std:zone($minutes as xs:integer) as xs:string {
    if ($minutes eq 1000) then '' else if ($minutes eq 0) then 'Z'
    else (if ($minutes lt 0) then '-' else '+') ||
         std:digits(abs($minutes) idiv 60,2) || ':' || std:digits(abs($minutes) mod 60,2)
};

(: A March-based Gregorian day number is continuous through year zero.
   Missing components use the XDM reference date for the primitive type. :)
declare function std:calendar-value($k as xs:string,$year as xs:integer,$month as xs:integer,
        $day as xs:integer,$ticks as xs:integer,$zone as xs:integer) as item()* {
    let $full := $k = ('dateTime','dateTimeStamp','date'), $clock := $k = ('dateTime','dateTimeStamp','time'),
        $y := if ($full or $k = ('gYear','gYearMonth')) then $year else 1972,
        $m := if ($full or $k = ('gMonth','gYearMonth','gMonthDay')) then $month
              else if ($k = ('time','gDay')) then 12 else 1,
        $d := if ($full or $k = ('gDay','gMonthDay')) then $day else if ($k eq 'time') then 31 else 1,
        $t := if ($clock) then $ticks else 0, $s := $t idiv 1000000000,
        $march-year := $y - (if ($m lt 3) then 1 else 0),
        $march-month := if ($m lt 3) then $m + 9 else $m - 3,
        $number := 365*$march-year + std:floor-div($march-year,4) - std:floor-div($march-year,100) +
                   std:floor-div($march-year,400) + ((153*$march-month + 2) idiv 5) + $d - 1,
        $key := $number*86400000000000 + $t - (if ($zone eq 1000) then 0 else $zone*60000000000),
        $ys := (if ($y lt 0) then '-' else '') || std:digits($y,4),
        $ms := std:digits($m,2), $ds := std:digits($d,2),
        $seconds := $s mod 60 + ($t mod 1000000000) * 0.000000001,
        $ts := std:digits($s idiv 3600,2) || ':' || std:digits(($s idiv 60) mod 60,2) || ':' ||
               (if ($seconds lt 10) then '0' else '') || string($seconds),
        $lex := if ($full) then $ys||'-'||$ms||'-'||$ds||(if ($clock) then 'T'||$ts else '')
                else switch ($k)
                case 'time' return $ts
                case 'gYearMonth' return $ys||'-'||$ms
                case 'gYear' return $ys
                case 'gMonthDay' return '--'||$ms||'-'||$ds
                case 'gDay' return '---'||$ds
                default return '--'||$ms
    return ($y,$m,$d,$t,$zone,$key,$lex || std:zone($zone))
};

declare function std:calendar-parse($kind as xs:string,$input as xs:string) as item()* {
    let $text := normalize-space($input), $len := string-length($text),
        $zulu := ends-with($text,'Z'), $offset := matches($text,'[+\-][0-9]{2}:[0-9]{2}$'),
        $body := substring($text,1,$len - (if ($zulu) then 1 else if ($offset) then 6 else 0)),
        $zh := if ($offset) then xs:integer(substring($text,$len - 4,2)) else 0,
        $zm := if ($offset) then xs:integer(substring($text,$len - 1,2)) else 0,
        $zone := if ($zulu) then 0 else if (not($offset)) then 1000
                 else ($zh*60+$zm) * (if (substring($text,$len - 5,1) eq '-') then -1 else 1),
        $clock := $kind = ('dateTime','dateTimeStamp','time'),
        $full := $kind = ('dateTime','dateTimeStamp','date'),
        $has-y := $full or $kind = ('gYear','gYearMonth'),
        $has-m := $full or $kind = ('gMonth','gMonthDay','gYearMonth'),
        $has-d := $full or $kind = ('gDay','gMonthDay'),
        $date := if ($full and $clock) then substring-before($body,'T') else $body,
        $time := if ($kind eq 'time') then $body else substring-after($body,'T'),
        $date-ok := if ($full) then matches($date,'^-?(0[0-9]{3}|[1-9][0-9]{3,})-[0-9]{2}-[0-9]{2}$')
                    else switch ($kind)
                      case 'gYearMonth' return matches($date,'^-?(0[0-9]{3}|[1-9][0-9]{3,})-[0-9]{2}$')
                      case 'gYear' return matches($date,'^-?(0[0-9]{3}|[1-9][0-9]{3,})$')
                      case 'gMonthDay' return matches($date,'^--[0-9]{2}-[0-9]{2}$')
                      case 'gMonth' return matches($date,'^--[0-9]{2}$')
                      case 'gDay' return matches($date,'^---[0-9]{2}$')
                      default return true()
    return if (not($date-ok) or ($clock and not(matches($time,'^[0-9]{2}:[0-9]{2}:[0-9]{2}(\.[0-9]+)?$')))
               or ($kind eq 'dateTimeStamp' and $zone eq 1000) or $zm gt 59 or ($offset and abs($zone) gt 840))
           then ()
           else let $unsigned := if (starts-with($date,'-')) then substring($date,2) else $date,
                    $yd := substring-before($unsigned||'-','-'),
                    $y := if ($has-y) then xs:integer($yd)*(if (starts-with($date,'-')) then -1 else 1) else 1972,
                    $m := if ($has-m) then xs:integer(substring($date, if ($has-y) then
                          string-length($date) - (if ($has-d) then 4 else 1) else 3,2)) else 1,
                    $d := if ($has-d) then xs:integer(substring($date,string-length($date) - 1)) else 1,
                    $h := if ($clock) then xs:integer(substring($time,1,2)) else 0,
                    $mi := if ($clock) then xs:integer(substring($time,4,2)) else 0,
                    $s := if ($clock) then xs:integer(substring($time,7,2)) else 0,
                    $n := xs:integer(substring(substring-after($time,'.')||'000000000',1,9)),
                    $next := $h eq 24 and $full,
                    $next-m := $next and $d eq std:days($y,$m), $next-y := $next-m and $m eq 12
                return if ($has-y and string-length($yd) gt 16) then 'overflow'
                       else if ($m lt 1 or $m gt 12 or $d lt 1 or $d gt std:days($y,$m) or
                          $h gt 24 or $mi gt 59 or $s gt 59 or ($h eq 24 and $mi+$s+$n ne 0)) then ()
                       else std:calendar-value($kind, $y+(if ($next-y) then 1 else 0),
                          if ($next-y) then 1 else if ($next-m) then $m+1 else $m,
                          if ($next-m) then 1 else if ($next) then $d+1 else $d,
                          ((($h mod 24)*60+$mi)*60+$s)*1000000000+$n, $zone)
};

declare function std:clock-part($part as xs:string,$ticks as xs:integer) as xs:decimal {
    if ($part eq 'hours') then $ticks idiv 3600000000000
    else if ($part eq 'minutes') then ($ticks idiv 60000000000) mod 60
    else ($ticks mod 60000000000)*0.000000001
};
