"""Compare ordered match boundaries against SXML with data supplied after compilation."""
from pathlib import Path
from tempfile import TemporaryDirectory
from check import xq
from coverage import BIND, compare

patterns = [('a|ab',''), ('ab|a',''), ('a+b',''), ('a+?',''), ('(ab|a)+b',''),
            ('(a?|ba)*b',''), ('^|$','m'), (r'\p{L}{2,3}','i'), (r'\b',''),
            ('a*',''), (r'[a-z-[aeiou]]+',''), ('a.+b','s')]
query = BIND + '(' + ','.join("string-join(tokenize($s(1)," + xq(pattern) + ',' +
                             xq(flags) + "), '|')" for pattern, flags in patterns) + ')'
texts = ['', 'ab', 'aab', 'abaaba', 'aaac', '𐐷xβ', 'ab\n', 'a\naab', 'a\rb', '^^']
with TemporaryDirectory() as tmp:
    compare(Path(tmp), 'regex-splits', query, [[s] for s in texts])

segment_query = BIND + r"""
for $m in matching-segments($s(1), '(?<first>a+?)(b|猫)?')
return (string($m instance of fn:matching-segment-record), $m?substring, string($m?position),
        for $k in ('first',2) let $g := $m?groups($k) where exists($g)
        return (string($g instance of fn:captured-group-record), string($g?position),
                string($g?nr), string($g?name), $g?value))
"""
with TemporaryDirectory() as tmp:
    compare(Path(tmp), 'regex-captures', segment_query, [[s] for s in ('', 'a', 'aa猫b', '𐐷aaab')])

replace_query = BIND + r"""
let $t := $s(1), $r := $s(2), $p := $s(3)
return (replace($t,'a|ab','X'), replace($t,'(a*)(猫|b)?',$r),
        replace($t,'(?<first>a+)(b)?','$<first>--$2'),
        replace($t,'a',$p,'q'),
        try {replace($t,'z+',$p)} catch err:FORX0004 {'invalid'},
        replace($t,'(?<first>a)(b|猫)?',function($m,$g){
            string-join((string($m instance of xs:untypedAtomic),$g?first,
                         string(map:contains($g,2)),$g(2)),'/')
        }), replace($t,'a',()))
"""
with TemporaryDirectory() as tmp:
    compare(Path(tmp), 'regex-replacements', replace_query,
            [['ab猫','$0','\\'],['a猫aa','$01-$2-$19','$'],['xx','$991','$<unknown>'],
             ['😀','\\$','ok'],['','$0001','\\\\'],['aa','$1','!']])

advanced = [(r'(?=(a+))\1',''), (r'(a)(?!((?:b|a)c))\1',''), (r'(?<=a|猫)b',''),
            (r'(?<!aa)ab',''), (r'(?=(a|ab))\1b',''), (r'(.)\1','i'),
            (r'(a?){90,120}b',''), (r'(?:a|b){50,52}?',''), (r'(a){95,}','')]
advanced_calls = []
for pattern, flags in advanced:
    expr = '$s(1),' + xq(pattern)
    advanced_calls.extend(['string(matches(' + expr + ',' + xq(flags) + '))',
                           'replace(' + expr + ',"[$0|$1]",' + xq(flags) + ')'])
with TemporaryDirectory() as tmp:
    compare(Path(tmp), 'regex-assertions', BIND + '(' + ','.join(advanced_calls) + ')',
            [[s] for s in ('', 'aab', '猫b', 'aaac', 'aAΣς𐐀𐐨', 'a' * 96 + 'b')])

folded_query = BIND + r"""
(string(matches($s(1),concat('[',codepoints-to-string((97,946)),']'))),
 replace($s(1),xs:string('a'),string-join(('x','y'))),
 try {matches($s(1),())} catch err:XPTY0004 {'missing pattern'},
 try {codepoints-to-string(55296)} catch err:FOCH0001 {'invalid scalar'},
 string-join((string(1),$s(1)),'/'))
"""
with TemporaryDirectory() as tmp:
    compare(Path(tmp), 'folded-regex-operands', folded_query, [[s] for s in ('', 'a', 'β', '𐐷a')])
