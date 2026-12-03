"""Check window membership, bound variables, short-circuiting and incomplete windows."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'windows',BIND+"""
      let $words := $s?*, $width := count($words) mod 3 + 1
      return (
        for sliding window $w in $words
          start $a at $i previous $before next $following when $a ne '-'
          only end $b at $j previous $prior next $after when $j - $i + 1 eq $width
          return string-join(('sliding',$i,$j,$a,$b,$before,$following,$prior,$after,$w) ! string(.),'|'),
        for tumbling window $w in $words
          start $a at $i when $a eq 'a'
          return 'start|' || $i || '|' || string-join($w,','),
        for tumbling window $w in $words
          start $a at $i when true()
          end $b at $j when $b eq 'z'
          return string-join(('end',$i,$j,$w)!string(.),'|'),
        try { for tumbling window $w in $words
                start $a when if ($a eq '!') then error(xs:QName('err:FOER0000')) else true()
                end $b when $b eq 'z'
                return 'checked|' || count($w)
        } catch * {local-name-from-QName($err:code)}
      )""", [[],['a'],['a','!','z','-','b','a'],['!','x'],['a','a','-','a','-'],['猫','z','猫','x']])
