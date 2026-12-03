"""Computed entries, embedded maps, and keyed or root JNodes in one constructor."""
from pathlib import Path
import tempfile
from coverage import BIND, compare

with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'map-constructors',BIND+'''
      let $keys := map:merge(for $i in 1 to 40 return map:entry($i, ($i,$s?1))),
          $child := jtree(map{'child': ($s?1,$s?2)})/*,
          $root := jtree(map{'extra':42}),
          $out := map{ $root, $keys, $child, <key>{$s?2}</key>:false() }
      return (map:size($out), $out(39), $out('child'), $out('extra'), $out($s?2),
        try {map:size(map{$keys, 39e0:'duplicate'})} catch * {local-name-from-QName($err:code)},
        try {map:size(map{$root, $root})} catch * {local-name-from-QName($err:code)},
        try {map:size(map{jtree([1,2])})} catch * {local-name-from-QName($err:code)},
        try {map:size(map{($keys,23)})} catch * {local-name-from-QName($err:code)},
        map:size(map{(),map{},jtree(map{})})) ! string(.)''',
        [['alpha','value'],['','𐀀'],['two','new'],['7','']])
