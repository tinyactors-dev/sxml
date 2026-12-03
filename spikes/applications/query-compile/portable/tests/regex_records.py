"""Retain distinct compiled regex methods and invoke them after map/array passage."""
from pathlib import Path
from tempfile import TemporaryDirectory

from coverage import BIND, compare

query = BIND + r"""
let $a := regex('(?<head>a+)(b)?'), $b := regex('B','i'),
    $selected := [$a,$b](if ($s(2) eq 'a') then 1 else 2),
    $methods := [$selected?matches,$selected?tokenize,$selected?replace,
                 $selected?analyze-string,$selected?matching-segments],
    $later := $a?replace,
    $input := $s(1)
return (string($selected instance of fn:compiled-regex-record), $selected?pattern, $selected?flags,
        string(empty(function-name($methods(1)))), string(function-arity($methods(3))),
        string($methods(1)($input)), $methods(2)($input),
        $methods(3)($input,function($all,$groups){'<' || string($all) || '>'}),
        $methods(4)($input)/* ! local-name(.), $methods(5)($input)?substring,
        $later($input,'$0-$<head>'))
"""
with TemporaryDirectory() as tmp:
    compare(Path(tmp), 'retained-regex-methods', query,
            [['abxB','a'],['abxB','b'],['𐐷aaacb','b'],['','a']])
