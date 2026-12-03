"""Cross-check value-preserving atomic relabelling and ordered choice coercion."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

query='''
declare function local:positive($n as xs:positiveInteger) { $n instance of xs:positiveInteger };
declare function local:tag($s as xs:NCName) { $s instance of xs:NCName };
declare function local:choice($x as (xs:positiveInteger | xs:NCName)) {
    if ($x instance of xs:positiveInteger) then 'int' else 'name' };
declare function local:decimal($n as xs:decimal) { string($n) };
declare function local:float($n as xs:float) { $n instance of xs:float };
declare function local:uri($u as xs:anyURI) { $u instance of xs:anyURI };
declare function local:hex($h as xs:hexBinary) { string($h) };
''' + BIND + '''
let $t := $s?1, $d := xs:decimal($s?2)
return (
  try { local:positive($d) } catch err:XPTY0004 {'value'},
  try { local:tag($t) } catch err:XPTY0004 {'value'},
  try { local:choice($d) } catch err:XPTY0004 {'value'},
  try { local:choice(xs:untypedAtomic($t)) } catch err:FORG0001 {'lexical'} catch err:XPTY0004 {'value'},
  local:decimal(xs:float('0.5')), local:float(xs:double($d)), local:uri($t),
  local:hex(xs:base64Binary('YQ=='))
) ! string(.)'''
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'implicit',query,[['Alpha','3.0'],['1','-4.1'],['x y','0'],
        [' a ','1.9'],['名','10000000000000000000'],['not:a','-0.00']])
