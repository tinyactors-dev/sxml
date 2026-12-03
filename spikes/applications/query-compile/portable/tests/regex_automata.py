"""Compare compiled XPath search automata with SXML at every tested runtime input."""
from pathlib import Path
from itertools import product
import tempfile
from coverage import BIND,compare
from check import xq

patterns=[
    ('^[A-Za-z][A-Za-z0-9]*$',''),('(ab|ba)+[0-9]?',''),('^(a?|ba)*b$',''),
    ('^a$','m'),('^$','m'),('^a.*b$','s'),('a.b',''),('^a$',''),('a{2,6}b',''),
    (r'\b(a|z)\B',''),(r'\p{Lu}+[\p{L}-[A-Z]]',''),(r'\i\c*',''),
    ('[a-z]+','i'),('[a-z-[aeiou]]+',''),(' A | B ','ix'),('(?:a|)z',''),
    (r'\p{IsBasicLatin}[^\d]',''),('(?<group>a)b',''),('a+?b','')]
calls=['matches($s?1,'+xq(pattern)+','+xq(flags)+')' for pattern,flags in patterns]
calls+=["try {matches($s?1,'(')} catch err:FORX0002 {true()}",
        "try {matches($s?1,'x','!')} catch err:FORX0001 {true()}"]
query=BIND+'('+','.join(calls)+') ! string(.)'
texts=['','ab1','x y','Ω猫','𐐷9','a\nb','a\n','\na\n','a\r','é','😀','0z_',
       *(''.join(x) for x in product('ab\n',repeat=3))]
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'regex-automata',query,[[t] for t in texts])
