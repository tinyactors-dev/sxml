"""Compare user and standard errors, wildcard matching and nested unwinding."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

query='''
declare namespace app="urn:app";
declare function local:raise($key,$desc,$v) {
    error(QName("urn:app","app:" || $key),$desc,$v)
};
'''+BIND+'''
let $name := $s?1, $msg := $s?2, $node := <v>{$name}</v>
return (
  try {local:raise($name,$msg,$node)}
    catch *:special {('local',string($err:code),$err:description,$err:value is $node)}
    catch app:* {('uri',expanded-QName($err:code),$err:description,$err:value is $node)},
  try { try {local:raise($name,$msg,$node)} catch err:* {0}
        finally { void(try {error()} catch * {$err:code}) } }
    catch * {($err:map?description,$err:map?value is $node,$err:map?code ! string(.),
              ends-with($err:module,'.xq'),$err:line-number gt 0,$err:column-number gt 0)},
  try {try {local:raise($name,$msg,$node)} catch app:* { 1 idiv xs:integer($s?3) }}
    catch err:* {($err:map?code ! string(.),exists($err:value))},
  try {error()} catch * {($err:description,expanded-QName($err:code),exists($err:additional))},
  try {error((),(),42)} catch * {($err:map?value,map:contains($err:map,'description'))}
) ! string(.)'''
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'catch-details',query,[['special','failed','0'],['arbitrary','猫','2'],['arbitrary','','0']])
