"""Differential checks with runtime operands on the real SXML and all three artifacts."""
import json
import random
from pathlib import Path
import tempfile
from check import COMPILER, SXML, execute, make, targets, xq

BIND='declare variable $s as array(*) external;'
def compare(work,name,query,inputs):
    app=work/name;app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="array:string" result="seq:string"/></interface><query source="main.xq"/></application>')
    (app/'main.xq').write_text(query)
    out=app/'out';make(app,out,'checked')
    expected=[]
    for case in inputs:
        prolog,body=query.split(BIND)
        oracle=app/'oracle.xq'
        oracle.write_text(prolog+'declare variable $s := '+xq(case)+'; serialize(array{'+body+'},map{"method":"json"})')
        expected.append(json.loads(execute([SXML,'xquery','--method=text',oracle])))
    actual=targets(out,inputs)
    for case,a,e in zip(inputs,actual,expected,strict=True):assert a==e,(name,case,list(zip(a,e)))
    print(f'{name}: {len(inputs)} runtime inputs matched SXML on C, JS and Wasm',flush=True)

def suite(work):
    rng=random.Random(4379)
    def decimal_text():
        digits=str(rng.randrange(1,10**rng.randint(2,34))).rjust(8,'0')
        at=rng.randrange(1,len(digits));sign=rng.choice(['','-'])
        return sign+digits[:at]+'.'+digits[at:]
    pairs=[[decimal_text(),decimal_text(),rng.choice(['+.5','-1.','invalid'])] for _ in range(24)]
    compare(work,'decimal',BIND+'''
let $a := xs:decimal($s(1)), $b := xs:decimal($s(2))
return ($a,$b,$a+$b,$a - $b,$a*$b,$a div $b,$a idiv $b,$a mod $b,$a lt $b,-$a,
        xs:integer($a), xs:boolean($a), 1.25*$b,$a instance of xs:decimal,
        ($a+$b) instance of xs:integer, xs:integer(1) instance of xs:decimal,
        sum(($a,2,$b)), avg(($a,2,$b)), min(($a,2,$b)),max(($a,2,$b)),
        count(distinct-values((1,xs:decimal("1"),$a))),
        $s(3) castable as xs:decimal, try { $a div 0 } catch err:FOAR0001 {"zero"}) ! string(.)''',
            [['-1.25','3',' .2 '],['.000002','0.37','1e2'],['1000000000000000000000.1','-0.1','.'],
             ['-0.000','-3.0','+'],['0.125','8','-.3'],['99999999999999999999999999999999999999','7',' 7. ']]+pairs)
    compare(work,'rounding',BIND+"""
let $n := xs:decimal($s(1)), $p := xs:integer($s(2))
return (abs($n),ceiling($n),floor($n),round($n),round($n,$p),round-half-to-even($n,$p),
  (for $mode in ('floor','ceiling','toward-zero','away-from-zero','half-to-floor','half-to-ceiling',
                'half-toward-zero','half-away-from-zero','half-to-even') return round($n,$p,$mode)),
  round(xs:integer($n),$p) instance of xs:integer) ! string(.)""",
           [['-2.5','0'],['2.5','0'],['-2.51','0'],['0.05','1'],['-99.5','-1'],['1365','-1'],
            ['12','-5'],['-12','-5'],['0.001','10'],['0','-2'],['-542.50','5000000000']])
    compare(work,'strings',BIND+'''
let $a := $s(1), $b := $s(2), $ci := "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive"
return (lower-case($a),upper-case($a),ends-with($a,$b,$ci),contains($a,$b,$ci),
        substring-before($a,$b,$ci),substring-after($a,$b,$ci),starts-with($a,$b,$ci),compare($a,$b,$ci),
        codepoint-equal($a,$b),codepoints-to-string(string-to-codepoints($a)),
        try {codepoints-to-string(55296+string-length($a))} catch err:FOCH0001 {"invalid"},
        translate($a,"aAa猫","Aβ"),all-equal(($a,$b),$ci),all-different(($a,$b),$ci),
        index-of(($a,$b,$a),$b,$ci),distinct-values(($a,$b),$ci)) ! string(.)''',
            [['AaB','a'],['Straße猫İ𐐷','SS'],['𐀀','\ue000'],['',''],['Å','å'],['J','j']])
    compare(work,'normalization',BIND+"""
let $a := $s(1)
return (for $f in ('nfc','NFD','  nFKc ','NFKD','FULLY-NORMALIZED','') return normalize-unicode($a,$f),
        normalize-unicode($a),try { normalize-unicode($a,$s(2)) } catch err:FOCH0003 {"invalid"})""",
           [[x,'nope'] for x in ('Åü','A\u030a','각각','\u0301x','x\u0315\u0300\u05ae',
           'ﬁ㈱ﷺ','𐐷','𝅗𝅥','ᅡ','')])
    compare(work,'positions',BIND+"""
let $t := $s(1), $start := xs:decimal($s(2)), $len := xs:decimal($s(3))
return (substring($t,$start,$len), subsequence(characters($t),$start,$len),substring($t,$start,()),
        substring-before-last($t,"a"),substring-after-last($t,"a"),items-at($s?*,(3,0,-1,8,2,2)),
        foot($s?*),trunk($s?*),parse-integer(" - F_f ",16),
        try {parse-integer($t,2)} catch err:FORG0012 {"bad"}) ! string(.)""",
           [['a猫ab','-2','4'],['','2','-1'],['a','0.5','2.5'],['Aa','999999999999999999','-1']])
    compare(work,'collections',BIND+'''
let $a := array { $s?* }, $m := map:put(map{}, $s(1), (1,2))
return (array:size(array:join(($a,$a))),array:head($a),array:tail($a)?*,array:reverse($a)?*,
        array:insert-before($a,2,("p","q"))?*,array:remove($a,(1,1))?*, array:get($a,1),
        map:keys($m), map:get($m,$s(1)),map:get($m,"?",9),map:contains(map:remove($m,$s(1)),$s(1)),
        insert-before($s?*,-1,("a","b")),remove($s?*,(0,1,1,999)),
        try {exactly-one(($s?*,1))} catch err:FORG0005 {"many"},
        try {array:head([])} catch err:FOAY0001 {"empty"}) ! string(.)''',[['a'],['猫','b','b']])
    compare(work,'unicode-collation',BIND+"""
let $u := 'http://www.w3.org/2005/xpath-functions/collation/unicode-case-insensitive',
    $a := $s(1), $b := $s(2)
return (contains($a,$b,$u),starts-with($a,$b,$u),ends-with($a,$b,$u),compare($a,$b,$u),
        substring-before($a,$b,$u),substring-after($a,$b,$u),
        substring-before-last($a,$b,$u),substring-after-last($a,$b,$u)) ! string(.)""",
           [['aİbi̇c','i̇'],['İ','i'],['İ','̇'],['i̇','İ'],['𐐷𐐏𐐷','𐐏'],['Aa','']])
    compare(work,'leaf-nodes',BIND+"""
let $p := processing-instruction {$s(1)} {($s(2),17)}
return (string($p), local-name($p),string(comment {$s(2)}),
   try {string(processing-instruction xml {$s(2)})} catch err:XQDY0064 {"xml"},
   try {string(processing-instruction {"bad:name"} {$s(2)})} catch err:XQDY0041 {"name"},
   try {string(processing-instruction ok {"?> " || $s(2)})} catch err:XQDY0026 {"end"},
   try {string(comment {$s(2) || "-"})} catch err:XQDY0072 {"comment"})""",
           [['p','  a猫'],['猫','b'],['𐐷','']])
    compare(work,'atomics',BIND+"""
let $a := xs:anyURI($s(1)), $b := xs:untypedAtomic($s(2))
return ($a instance of xs:anyURI,$a instance of xs:string,$b instance of xs:untypedAtomic,
        string($a),string($b),xs:decimal($b),contains($a,"a"),map:get(map{ $a : 1 },string($a)),
        string-length(codepoints-to-string((1,11,31)))) ! string(.)""",
           [[' a ','42'],['http://a','  -1.5 ']])
    compare(work,'qnames',BIND+"""
let $q := QName($s(1),concat("p:",$s(2))), $r := QName($s(1),concat("r:",$s(2)))
return (string($q),$q eq $r,$q ne $r,compare($q,$r),compare($q,QName("urn:z","x")),
        string(min(($r,$q))),map:get(map{$q : 12},$r),
        try {error($q)} catch Q{urn:a}oops {"named"} catch * {"other"}) ! string(.)""",
           [['urn:a','oops'],['urn:c','猫']])
    compare(work,'default-collation','declare default collation "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive";'+BIND+'''
let $m := map{ $s(1):1, $s(2):2 }
return (default-collation(), $s(1) eq $s(2), compare($s(1),$s(2)), starts-with($s(1),$s(2)),
        distinct-values($s?*), (for $x in $s?* order by $x return $x), map:size($m)) ! string(.)''',
            [['Z','z','a','B'],['a','A','c','C']])

def module_collations(work):
    module=work/'ascii.xqm'
    module.write_text("""module namespace m="urn:ascii";
      declare default collation "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive";
      declare function m:check($a as xs:string,$b as xs:string) { ($a eq $b,compare($a,$b),compare#2($a,$b)) };
    """)
    query='import module namespace m="urn:ascii" at "'+module.as_uri()+'";'+BIND+"""
    (m:check($s(1),$s(2)),$s(1) eq $s(2),compare($s(1),$s(2))) ! string(.)"""
    compare(work,'module-collation',query,[['A','a'],['b','B']])

def stylesheet(work):
    app=work/'sheet';app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="array:string" result="seq:string"/></interface><stylesheet source="main.xsl"/></application>')
    sheet=app/'main.xsl'
    sheet.write_text("""<xsl:stylesheet version="4.0" xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
    <xsl:param name="s" as="array(*)" required="yes"/>
    <xsl:template match="/"><xsl:for-each select="tail($s?*)">
      <xsl:sort select="." order="{$s(1)}" collation="http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive"/>
      <xsl:sequence select="concat(normalize-unicode(.), ':', string(round(xs:decimal('1.25') * string-length(.),1)))"/>
    </xsl:for-each></xsl:template></xsl:stylesheet>""")
    out=app/'out';make(app,out,'auto')
    inputs=[['ascending','Z','a','A','ä'],['descending','z','a','Z'],['ascending']]
    actual=targets(out,inputs)
    for result,case in zip(actual,inputs,strict=True):
        oracle=app/'reference.xq'
        oracle.write_text('serialize(array{transform(map{"stylesheet-node":doc("'+sheet.as_uri()+'"),'
                          '"source-node":document{<root/>},"delivery-format":"raw",'
                          '"stylesheet-params":map{QName("","s"):'+xq(case)+'}})?output},map{"method":"json"})')
        assert result==json.loads(execute([SXML,'xquery','--method=text',oracle]))
    print('XSLT: 3 runtime sort, collation, normalization and decimal cases matched SXML on all targets',flush=True)

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as work:
        suite(Path(work));module_collations(Path(work));stylesheet(Path(work))
