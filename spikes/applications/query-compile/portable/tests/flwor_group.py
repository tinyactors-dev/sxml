"""Exercise XQuery grouping with runtime tuples, key collations and empty keys."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'group-by',BIND+'''
    for $w at $position in $s?*
    let $values := ($position,$position + 100)
    group by $size := if ($w eq '-') then () else string-length($w),
             $key := substring($w,1,1) collation "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive"
    return string-join(($key,string($size),$w,string-join($values!string(.),',')),'|')
    ''', [[],['A'],['Ab','ab','A','a','ac','Ac','-','bb','-'],['猫','猫','猫a','猫A']])
