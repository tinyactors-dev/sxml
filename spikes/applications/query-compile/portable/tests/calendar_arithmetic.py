"""Date arithmetic, timezone adjustment and XPath 4.0 accessors on runtime data."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'calendar-arithmetic',BIND+'''
        let $v := xs:dateTime($s?1), $delta := xs:dayTimeDuration($s?2), $m := xs:yearMonthDuration($s?3),
            $d := xs:date($v), $t := xs:time($v), $g := xs:gMonthDay($d),
            $zone := xs:dayTimeDuration($s?4)
        return ($v+$delta,$delta+$v,$v - $delta,$d+$m,$d - $m,$t+$delta,$t - $delta,
            $v - xs:dateTime('1970-01-01T00:00:00Z'), $t - xs:time('01:00:00Z'),
            days-in-month($v),count(year-from-dateTime($g)),month-from-dateTime($g),day-from-dateTime($g),
            count(seconds-from-dateTime($d)),timezone-from-dateTime($g),
            try {adjust-dateTime-to-timezone($v,$zone)} catch * {local-name-from-QName($err:code)},
            try {adjust-date-to-timezone($d,$zone)} catch * {local-name-from-QName($err:code)},
            try {adjust-time-to-timezone($t,$zone)} catch * {local-name-from-QName($err:code)},
            adjust-dateTime-to-timezone($v,()),adjust-time-to-timezone($t),implicit-timezone(),
            seconds(duration-to-seconds($delta)), seconds(xs:decimal('-0.0000000019')),
            try {$m+$t} catch * {local-name-from-QName($err:code)},
            try {$d - $t} catch * {local-name-from-QName($err:code)}) ! string(.)''',
        [['2000-03-31T00:30:00-02:00','-PT6H','-P1M','PT14H'],
         ['2001-05-31T23:00:05.5Z','PT365H','P1M','-PT14H'],
         ['-0001-12-31T23:59:59.999999999Z','PT0.000000001S','P2M','PT0S'],
         ['0000-01-03T03:00:00','-P366D','-P1200M','PT0.5S'],
         ['1900-03-01T10:00:00+10:00','P36524D','P1200M','PT14H1M'],
         ['2000-02-29T00:00:00Z','P146097D','P12M','-PT2H30M'],
         ['1970-01-01T12:00:00+14:00','-P146097D','P4800M','-PT14H']])
    compare(Path(tmp),'unix-time',BIND+'''
        (unix-dateTime(), unix-dateTime(()),
         try {unix-dateTime(xs:integer($s?1))} catch * {local-name-from-QName($err:code)}) ! string(.)''',
        [[n] for n in ['0','-1','1','-2203977600000','2147483648','9223372036854775809',
                      '-18446744073709551615','18446744073709551616']])
