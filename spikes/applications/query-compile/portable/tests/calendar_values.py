"""Exercise runtime lexical and typed Gregorian values against SXML across targets."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'calendar',BIND+'''
        let $s1 := $s?1
        return ($s1 castable as xs:dateTime, $s1 castable as xs:dateTimeStamp,
            try {
                let $a := xs:dateTime($s1), $b := xs:dateTimeStamp('2000-03-01T00:00:00Z'),
                    $date := xs:date($a), $time := xs:time($a)
                return ($a, $date, $time, xs:gYearMonth($a), xs:gYear($a),
                        xs:gMonthDay($date), xs:gDay($date), xs:gMonth($date),
                        $a instance of xs:dateTimeStamp, $b instance of xs:dateTime,
                        string(dateTime($date,$time)), year-from-dateTime($a), day-from-date($date),
                        month-from-date($date), days-in-month(xs:gYearMonth($date)), hours-from-time($time), minutes-from-dateTime($a),
                        seconds-from-time($time), timezone-from-date($date), $a eq $b, $a lt $b,
                        deep-equal($a,$b), map:contains(map{$b:1},$a),
                        min(($a,$b)), xs:untypedAtomic($s1) = $a,
                        try { xs:dateTimeStamp($date) } catch * {local-name-from-QName($err:code)})
            } catch * {local-name-from-QName($err:code)}, count(timezone-from-time(()))) ! string(.)''',
        [[s] for s in ['2000-03-01T00:00:00','2000-02-29T24:00:00Z','2000-03-01T02:00:00+02:00',
          '1900-02-29T00:00:00','2001-12-31T24:00:01Z','-0001-12-31T24:00:00Z','-0000-02-29T12:59:09.00001-14:00',
          '2024-06-10T15:45:19.123456789987+14:00','12345678901234567-01-01T00:00:00Z',
          '00001-01-01T00:00:00Z','2004-12-31T24:00:00','2026-01-01T12:00:00+14:01','bad']])
    kinds = ['date','time','gYearMonth','gYear','gMonthDay','gDay','gMonth']
    fields = [f'try {{xs:{kind}($s?1)}} catch * {{local-name-from-QName($err:code)}}' for kind in kinds]
    compare(Path(tmp),'calendar-partials',BIND+'('+','.join(fields)+') ! string(.)',
            [[s] for s in ['--02','---31Z','--02-29+01:30','--02-30','-0000','0000-10Z','16:02:03.5Z',
                          '24:00:00+01:00','2001-12-31-11:00','+2001','--01--','--00',' 1234567890123456 ']])
