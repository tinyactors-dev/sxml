"""Exercise portable collation weights, type identity and whitespace token matching."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

query = BIND + """
let $uris := ('codepoint', 'html-ascii-case-insensitive','unicode-case-insensitive')
return (for $name in $uris
    let $u := 'http://www.w3.org/2005/xpath-functions/collation/' || $name,
        $k := collation-key($s?1, $u), $other := collation-key($s?2, $u)
    return (collation-available($u), string($k), $k instance of xs:base64Binary,
        ($k eq $other) eq (compare($s?1,$s?2,$u) eq 0),
        ($k lt $other) eq (compare($s?1,$s?2,$u) lt 0),
        contains-token(($s?1, 'spare'), $s?2, $u)),
    collation-available('urn:absent'),
    try {contains-token((),'', 'urn:absent')} catch err:FOCH0002 {'unknown'},
    string(collation-key#1($s?2))
) ! string(.)
"""

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp), 'collation-keys', query, [
        ['', ''], ['a\tB\rc\nd', ' b '], ['İ','i̇'], ['𐐷猫','𐐏猫'],
        ['a\u00a0b','b'], ['AB', 'ab'], ['abc', 'spare'], ['a', 'a b']])
