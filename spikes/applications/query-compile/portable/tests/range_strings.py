"""Check XML 1.1 scalar ranges, including endpoints outside the word representation."""
from pathlib import Path
from tempfile import TemporaryDirectory
from coverage import BIND, compare
from check import targets

query = BIND + """
let $lo := xs:integer($s(1)), $hi := xs:integer($s(2))
return try {let $text := codepoints-to-string($lo to $hi)
            return (string(string-length($text)), substring($text,1,2),substring($text,string-length($text)))}
       catch err:FOCH0001 {'invalid scalar'}
"""
with TemporaryDirectory() as tmp:
    app = Path(tmp)
    compare(app, 'range-strings', query,
            [[str(a),str(b)] for a,b in [(65,90),(1,3),(55295,55296),(65532,65534),
                                          (65536,65544),(1114111,1114111),(-2,1),(9,5)]])
    huge = [['65','4294967296'],['65536','1114112'],['-18446744073709551616','2']]
    assert targets(app/'range-strings/out',huge) == [['invalid scalar']] * len(huge)
    print('Three oversized intervals reported FOCH0001 on all targets', flush=True)
