"""Compare pre-test and post-test higher-order iteration on live accumulators."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

query = BIND + """
let $n := xs:integer($s?1),
    $step := fn($state, $position) {
        map:put($state, 'positions', array:append($state?positions, $position))
    },
    $initial := map { 'positions': [] },
    $done := fn($state) { array:size($state?positions) ge $n },
    $more := fn($state) { not($done($state)) }
return (
    string-join(do-until($initial,$step,$done)?positions?* ! string(.), ','),
    string-join(while-do($initial,$more,$step)?positions?* ! string(.), ','),
    count(while-do((),false#0,error#0)),
    try { do-until((),error#0,true#0) } catch err:FOER0000 { 'action ran' }
) ! string(.)
"""

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp), 'higher-order-loops', query, [[str(n)] for n in (-2, 0, 1, 3, 11)])
