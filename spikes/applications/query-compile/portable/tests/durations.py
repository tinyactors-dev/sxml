"""Compare signed durations, canonical strings, subtype projection and map keys."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

query = BIND + '''
let $raw := $s?1
return (
    $raw castable as xs:duration,
    $raw castable as xs:yearMonthDuration,
    $raw castable as xs:dayTimeDuration,
    try {
        let $d := xs:duration($raw),
            $ym := xs:yearMonthDuration($d), $dt := xs:dayTimeDuration($d)
        return (string($d), string($ym), string($dt), years-from-duration($d), months-from-duration($d),
            days-from-duration($d), hours-from-duration($d), minutes-from-duration($d), seconds-from-duration($d),
            $d instance of xs:duration, $ym instance of xs:yearMonthDuration, $dt instance of xs:yearMonthDuration,
            $d eq $ym, $d eq $dt, $ym ge xs:yearMonthDuration('P1Y'), $dt le xs:dayTimeDuration('PT1S'),
            xs:untypedAtomic($raw) = $d, map:contains(map{$d:'hit'},xs:duration(string($d))), deep-equal($d, xs:duration(string($d))),
            try { $d gt $d } catch * {local-name-from-QName($err:code)})
    } catch * {local-name-from-QName($err:code)},
    count(months-from-duration(()))
) ! string(.)'''
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'duration',query,[[s] for s in [
        'P0D','-P0M','PT0.02500009S','PT0.123456789987S','P1Y18M2DT49H93M73.02S',
        '-P9Y13MT37.125S',' -PT1.01S ','P9223372036854775807M','PT9223372036854775807.2S',
        'P9223372036854775808M','P','PT','P1DT','PT.5S','P1M1Y','P1.5D','P0DT0H0M0S','P1Y']])

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'duration-arithmetic',BIND+'''
    let $d := xs:duration($s?1), $f := xs:double($s?2),
        $dt := xs:dayTimeDuration($d), $ym := xs:yearMonthDuration($d)
    return (
        try {$d*$f} catch * {local-name-from-QName($err:code)},
        try {$f*$dt} catch * {local-name-from-QName($err:code)},
        try {$ym div $f} catch * {local-name-from-QName($err:code)},
        try {$dt div $f} catch * {local-name-from-QName($err:code)},
        try {$ym + xs:yearMonthDuration('P1Y')} catch * {local-name-from-QName($err:code)},
        $dt - xs:dayTimeDuration('PT0.2S'), $ym div xs:yearMonthDuration('P1Y'),
        $dt div xs:dayTimeDuration('PT0.0001S'),
        try {avg(($ym,xs:yearMonthDuration('P1M')))} catch * {local-name-from-QName($err:code)},
        try {sum(($dt,xs:dayTimeDuration('PT2S')))} catch * {local-name-from-QName($err:code)},
        min(($d,$dt,$ym)), max(($d,$dt,$ym)),
        try {sum(($ym,$dt))} catch * {local-name-from-QName($err:code)},
        try {$ym div xs:yearMonthDuration('P0M')} catch * {local-name-from-QName($err:code)},
        try {$ym + $dt} catch * {local-name-from-QName($err:code)},
        try {$d + $d} catch * {local-name-from-QName($err:code)},
        try {$ym mod $ym} catch * {local-name-from-QName($err:code)}
    ) ! string(.)''', [
        ['P1M','0.5'],['-P1M','0.5'],['P1Y3MT0.000000003S','0.5'],
        ['-P3MT0.000000005S','-0.5'],['PT0.1S','3'],['PT0S','0'],
        ['P9223372036854775807M','2'],['PT2S','INF'],['PT2S','-INF'],['P1M','NaN']])
