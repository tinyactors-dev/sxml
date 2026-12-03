"""Exercise overlapping substring positions, separators and higher-order key selection."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'extreme-items',BIND+"""
      let $values := $s?*, $fold := 'http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive',
          $pick := highest#3, $positions := index-of-substring#2,
          $key := function($v) { if ($v eq '-') then () else [string-length($v),$v] }
      return (
        $pick($values,$fold,$key), '|', lowest($values,$fold,$key), '|',
        unordered(insert-separator($values,('::','-'))),
        $positions(string-join($values),$s?*[1]) ! string(.),
        try { highest($values, (), function($v){xs:untypedAtomic($v)}) } catch * {local-name-from-QName($err:code)},
        try { lowest($values, (), function($v){xs:double($v)}) } catch * {local-name-from-QName($err:code)},
        sort($values,$fold,$key), lowest((),(),function(){0})
      ) ! string(.)""", [[],['aa','a','aaa','AA','aa'],['','𐐷','𐐷','-'],['1','-1','+1','1.0','NaN'],['-','-'],['a','A','b','B']])
