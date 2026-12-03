"""Run the XQuery library's reachability walk over cyclic and disconnected XML graphs."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

query = BIND + """
let $doc := <graph>{
    for $name at $position in ('a','b','c','d')
    return <vertex id="{$name}" edges="{$s($position)}"/>
}</graph>,
$step := fn($v) {let $keys := tokenize(string($v/@edges)) return $doc/vertex[@id = $keys]},
$start := $doc/vertex[@id=$s?5],
$walk := transitive-closure#2
return ($walk($start,$step) ! string(@id), string(count(transitive-closure((),$step))))
"""

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp), 'graph-closure', query, [
        ['b c','d','d','','a'], ['b','c','a','','a'], ['a','','','','a'],
        ['','','','','a'], ['b','','d','c','d'], ['b','','','','absent']])
