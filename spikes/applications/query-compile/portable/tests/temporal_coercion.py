"""XPath 4.0 function conversion can relabel temporal values without changing their value."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'temporal-coercion','''
    declare function local:days($d as xs:dayTimeDuration) {$d};
    declare function local:months($d as xs:yearMonthDuration) {$d};
    declare function local:stamp($d as xs:dateTimeStamp) {$d};
    '''+BIND+'''
    let $d:=xs:duration($s?1), $t:=xs:dateTime($s?2)
    return (try {local:days($d)} catch * {local-name-from-QName($err:code)},
            try {local:months($d)} catch * {local-name-from-QName($err:code)},
            try {duration-to-seconds($d)} catch * {local-name-from-QName($err:code)},
            try {local:stamp($t) instance of xs:dateTimeStamp} catch * {local-name-from-QName($err:code)},
            duration-to-seconds(xs:yearMonthDuration('P0M'))) ! string(.)''',[
                ['PT0S','2000-01-01T01:02:03Z'],['P2M','2000-01-01T01:02:03'],
                ['-PT0.45S','2000-01-01T01:02:03+02:00'],['P1M1D','2000-01-01T01:02:03']])
