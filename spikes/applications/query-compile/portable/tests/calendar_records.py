"""Compare Gregorian record construction, errors and type annotations across artifacts."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'calendar-records',BIND+"""
    let $x := $s?1, $kind := $s?2, $zone := xs:dayTimeDuration($s?3),
        $m := switch ($kind)
              case 'date' return {'year':xs:untypedAtomic($x),'month':2,'day':29}
              case 'month' return {'month':xs:integer($x)}
              case 'time' return {'hours':23,'minutes':59,'seconds':xs:decimal($x)}
              case 'full' return {'year':xs:integer($x),'month':12,'day':31,'hours':1,'minutes':2,'seconds':3.25}
              case 'bad' return {'year':xs:integer($x),'day':1}
              default return {'day':<n>{$x}</n>},
        $f := build-dateTime#1
    return try {
        let $v := $f(map:put($m,'timezone',$zone)), $r := parts-of-dateTime($v)
        return (string($v),type-of($v),type-of($r),string($r instance of fn:dateTime-record),
                map:keys($r),$r?*!string(.),string(build-dateTime($r)),
                string(build-dateTime(map:remove($r,'timezone'))),count(parts-of-dateTime(())) ! string(.))
    } catch * {local-name-from-QName($err:code)}""",
        [['2000','date','PT0S'],['1900','date','PT0S'],['-4','full','PT5H30M'],['1','day','-PT14H'],
         ['13','month','PT0S'],['2','month','PT14H1M'],['2','month','PT15S'],['1','bad','PT0S'],
         ['12.12345678999','time','PT0S'],['60','time','PT0S'],['-0.0000000001','time','PT0S'],
         ['9223372036854775808','full','PT0S'],['bad','day','PT0S']])
