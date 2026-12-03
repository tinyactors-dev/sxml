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
