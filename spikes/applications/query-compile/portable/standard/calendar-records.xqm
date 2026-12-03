module namespace std = "urn:sxml:compiler:standard:calendar-records";
import module namespace cal = "urn:sxml:compiler:standard:calendar" at "calendar.xqm";

declare function std:parts-of-dateTime($value as xs:anyAtomicType?) as fn:dateTime-record? {
    if (empty($value)) then () else {
        'year':year-from-dateTime($value), 'month':month-from-dateTime($value), 'day':day-from-dateTime($value),
        'hours':hours-from-dateTime($value), 'minutes':minutes-from-dateTime($value),
        'seconds':seconds-from-dateTime($value), 'timezone':timezone-from-dateTime($value)}
};

declare %private function std:kind($record as map(*)) as xs:string {
    let $parts := string-join(for $field in ('year','month','day','hours','minutes','seconds')
                              where exists($record($field)) return $field, ' ')
    return switch ($parts)
        case 'year month day hours minutes seconds' return if (exists($record?timezone)) then 'dateTimeStamp' else 'dateTime'
        case 'year month day' return 'date'
        case 'hours minutes seconds' return 'time'
        case 'year month' return 'gYearMonth'
        case 'year' return 'gYear'
        case 'month day' return 'gMonthDay'
        case 'month' return 'gMonth'
        case 'day' return 'gDay'
        default return error(xs:QName('err:FODT0005'))
};

declare function std:build-dateTime($input as map(*)?) as xs:anyAtomicType? {
    if (empty($input)) then () else
    let $r as fn:dateTime-record := $input,
        $kind := std:kind($r),
        $year := ($r?year,1972)[1], $month := ($r?month,1)[1], $day := ($r?day,1)[1],
        $hours := ($r?hours,0)[1], $minutes := ($r?minutes,0)[1],
        $nanos := xs:integer(($r?seconds,0)[1]*1000000000),
        $tz := duration-to-seconds($r?timezone)
    return if ($year lt -9223372036854775808 or $year gt 9223372036854775807) then error(xs:QName('err:FODT0001'))
           else if ($month lt 1 or $month gt 12 or $day lt 1 or $day gt cal:days($year,$month) or
                    $hours lt 0 or $hours gt 23 or $minutes lt 0 or $minutes gt 59 or
                    $nanos lt 0 or $nanos ge 60000000000) then error(xs:QName('err:FORG0001'))
           else if (abs($tz) gt 50400 or $tz mod 60 ne 0) then error(xs:QName('err:FODT0003'))
           else let $zone := if (empty($tz)) then 1000 else $tz idiv 60,
                    $ticks := ($hours*3600 + $minutes*60)*1000000000 + $nanos,
                    $text := cal:calendar-value($kind,$year,$month,$day,$ticks,$zone)[last()]
                return switch ($kind)
                    case 'dateTimeStamp' return xs:dateTimeStamp($text)
                    case 'dateTime' return xs:dateTime($text)
                    case 'date' return xs:date($text)
                    case 'time' return xs:time($text)
                    case 'gYearMonth' return xs:gYearMonth($text)
                    case 'gYear' return xs:gYear($text)
                    case 'gMonthDay' return xs:gMonthDay($text)
                    case 'gMonth' return xs:gMonth($text)
                    default return xs:gDay($text)
};
