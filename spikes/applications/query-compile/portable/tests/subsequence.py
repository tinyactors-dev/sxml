"""Live sequence search with shared nodes, overlapping candidates and callbacks."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

query = BIND + """
let $source := string-to-codepoints($s?1), $needle := string-to-codepoints($s?2),
    $p := fn($a,$b) { $a mod 32 eq $b mod 32 }, $n := <item>{$s?1}</item>,
    $copies := replicate($n, string-length($s?1))
return (
    contains-subsequence($source,$needle), starts-with-subsequence($source,$needle),
    ends-with-subsequence($source,$needle), contains-subsequence($source,$needle,$p),
    contains-subsequence($copies, $n, fn($x,$y) { $x is $y }), count($copies),
    contains-subsequence(($s?*, map{'q': [$n]}), map{'q': [<item>{$s?1}</item>]}),
    contains-subsequence($source, $needle, fn(){()}),
    try { contains-subsequence($source, $needle, fn(){error()}) } catch err:FOER0000 {'called'}
) ! string(.)
"""

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp), 'subsequence-search', query, [
        ['', ''], ['ABABABAC', 'ABAC'], ['ABABAC', 'abac'], ['猫𐐷猫', '𐐷猫'],
        ['ab', 'abc'], ['text', ''], ['', 'x']])
