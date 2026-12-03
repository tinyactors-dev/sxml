"""Pass static configuration through nested XQuery calls with live inputs."""
from pathlib import Path
from tempfile import TemporaryDirectory
from check import xq
from coverage import BIND, compare

with TemporaryDirectory() as tmp:
    work = Path(tmp)
    module = work / 'search.xqm'
    module.write_text(r'''module namespace s="urn:search";
        declare function s:apply($input as xs:string, $p as xs:string, $flags as xs:string) {
            replace($input,$p,'[$0]',$flags)
        };
        declare function s:wrapped($flags as xs:string,$chars as xs:string,$input as xs:string) {
            let $pattern := '[' || $chars || ']+'
            return s:apply($input,$pattern,$flags)
        };
    ''')
    calls = ["s:wrapped('i','a-z',$s(1))", "s:wrapped('','猫',$s(1))"]
    calls.extend("s:apply($s(1)," + xq(chr(cp)) + ",'')" for cp in range(97,123))
    calls.extend("s:apply($s(1)," + xq(str(i)) + ",'')" for i in range(15))
    query = f'import module namespace s="urn:search" at "{module.as_uri()}";' + BIND + '(' + ','.join(calls) + ')'
    compare(work, 'cross-module-patterns', query, [[s] for s in ('aA7z','15猫猫', '', '𐐷a')])
