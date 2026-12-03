from pathlib import Path
import tempfile

from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'constructor-text',BIND+"""
    let $parts := switch($s?1)
        case 'empty' return ()
        case 'zero' return ''
        case 'map' return (['a'], map{})
        default return ([$s?1,[<v>{$s?2}</v>,(),2]],'',$s?3)
    return (
      try { let $t:=text{$parts} return (string(count($t)),string($t),string(count(<w>{$t}</w>/text()))) }
          catch * {local-name-from-QName($err:code)},
      try { string(attribute xml:id {$parts}) } catch * {local-name-from-QName($err:code)},
      try { string(attribute name {$parts}) } catch * {local-name-from-QName($err:code)},
      try { string(comment {$parts}) } catch * {local-name-from-QName($err:code)},
      try { string(processing-instruction p {$parts}) } catch * {local-name-from-QName($err:code)})""",
      [['empty'],['zero'],['map'],['  a','b','  c '],['a--b','x','y'],['?>','猫','z']])
