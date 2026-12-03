"""Binary numeric operations with external inputs on C, standalone JS and Wasm."""
from pathlib import Path
import json
import math
import tempfile
from check import COMPILER, make, targets, TEST, SXML, execute, xq
from coverage import BIND, compare

def transcendentals(work):
    app=work/'transcendentals';app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="array:string" '
                               'result="seq:string"/></interface><query source="main.xq"/></application>')
    unary='acos asin atan cos cosh exp exp10 log log10 sin sinh sqrt tan tanh'.split()
    body='let $x:=xs:double($s(1)), $y:=xs:double($s(2)) return ('+', '.join(
        ['math:'+f+'($x)' for f in unary]+['math:atan2($x,$y)','math:pow($x,$y)',
        'math:pow($x,xs:integer($s(3)))','math:pi()','math:e()'])+') ! string(.)'
    (app/'main.xq').write_text(BIND+body);out=app/'out';make(app,out,'checked')
    cases=[[x,y,n] for x,y,n in [
        ('-0','-0','9007199254740993'),('0','-1','-3'),('1','NaN','0'),('NaN','0','0'),
        ('-1','INF','9007199254740993'),('INF','-INF','2'),('-INF','3','3'),
        ('0.125','4.5','-3'),('-0.75','2.2','-4'),('5e-324','2','3'),
        ('1.7976931348623157e308','-0.01','2'),('700','1.25','-2'),('1.0000000000000002','0.5','4096')]]
    rows=json.loads(execute(['node',TEST/'targets.mjs',out,'--independent'],input=json.dumps(cases).encode()))
    query=app/'oracle.xq'
    for case,backends in zip(cases,rows,strict=True):
        query.write_text('declare variable $s := '+xq(case)+'; serialize(array{'+body+'},map{"method":"json"})')
        expected=json.loads(execute([SXML,'xquery','--method=text',query]))
        for target,values in backends.items():
            for name,a,b in zip(unary+['atan2','pow','pown','pi','e'],values,expected,strict=True):
                if a==b:continue
                x,y=float(a),float(b)
                assert math.isfinite(y) and y!=0 and abs(x-y)<=2*math.ulp(y),(case,target,name,a,b)
    print(f'{len(cases)} external math inputs on C, JS and Wasm matched SXML within two ulps; special values and signed zero checked exactly',flush=True)

def stylesheet(work):
    app=work/'floating-sheet';app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="array:string" '
                               'result="seq:string"/></interface><stylesheet source="main.xsl"/></application>')
    sheet=app/'main.xsl'
    sheet.write_text("""<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
        xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:math="http://www.w3.org/2005/xpath-functions/math">
        <xsl:param name="s" as="array(*)" required="yes"/>
        <xsl:template match="/"><xsl:for-each select="$s?*">
          <xsl:sort select="xs:double(.)"/>
          <xsl:sequence select="concat(., '=', string(math:sqrt(abs(xs:float(.)))))"/>
        </xsl:for-each></xsl:template></xsl:stylesheet>""")
    cases=[['NaN','-0','2','INF','0','-2','-INF'],['5e-324','0.125','23'],[]]
    out=app/'out';make(app,out,'auto')
    for row,case in zip(targets(out,cases),cases,strict=True):
        oracle=app/'oracle.xq'
        oracle.write_text('serialize(array{transform(map{"stylesheet-node":doc("'+sheet.as_uri()+'"),'
                          '"source-node":document{<root/>},"delivery-format":"raw",'
                          '"stylesheet-params":map{QName("","s"):'+xq(case)+'}})?output},map{"method":"json"})')
        assert row==json.loads(execute([SXML,'xquery','--method=text',oracle])),(row,case)
    print('XSLT numeric sorting and square root matched SXML on all three targets',flush=True)

def suite(work):
    # The unboxed backend uses the declared binary layouts without allocating
    # intermediates, including a real f32 rounding inside an f64 expression.
    app=COMPILER/'examples/checked/calibration'
    cases=[{'raw':16777216,'offset':-1,'scale':0.5},{'raw':1.5,'offset':-3.5,'scale':0.1},
           {'raw':1,'offset':1,'scale':-1}]
    for frontend in ('auto','checked'):
        out=work/('kernel-'+frontend);make(app,out,frontend)
        rows=targets(out,cases)
        assert rows==[8388608,0.5,0],rows
        if frontend=='auto':
            assert 'fp-kernel' in (out/'lowered.xml').read_text()
            generated=(out/'app.c').read_text()
            assert 'fp_parse(' not in generated and 'fp_calc(' not in generated
    print('Typed f32/f64 expression matched on three targets through both frontends',flush=True)
    stylesheet(work)
    transcendentals(work)
    compare(work,'native-sqrt',BIND+"""
let $d:=xs:double($s(1)) return (math:sqrt($d), math:sqrt(()), math:pi()) ! string(.)""",
            [['-0'],['NaN'],['INF'],['-2'],['2'],['4'],['5e-324']])
    compare(work,'binary-arithmetic',BIND+'''
let $a:=xs:float($s(1)), $b:=xs:float($s(2)), $d:=xs:double($s(1))
return ($a,$d,$a+$b,$a - $b,$a*$b,$a div $b,$a mod $b,-$a,abs($a),
        $d+$b,$d div $b,$d mod $b,($a+$b) instance of xs:float,($a+$d) instance of xs:double,
        $a instance of xs:decimal,$a instance of xs:numeric,boolean($a),xs:boolean($d),
        $a eq $b,$a ne $b,$a lt $b,$a le $b,$a gt $b,$a ge $b,
        compare($a,$b),min(($a,$b)),max(($a,$b)),sum(($a,$b)),avg(($a,$b)),
        map:contains(map{$a:1},$b),count(distinct-values(($a,$b)))) ! string(.)''',
        [['1.01','2.3'],['-0','-0'],['0','-0'],['NaN','NaN'],['INF','-INF'],
         ['3.4028235e38','-3'],['1e-45','1e-38'],['-7','3'],['16777217','1'],
         ['5e-324','1'],['1.7976931348623157E308','2'],['-1e-100','INF']])
    compare(work,'binary-casts',BIND+'''
let $a:=xs:double($s(1)), $f:=xs:float($s(1))
return ($a,$f,$s(2) castable as xs:double,$s(2) castable as xs:float,number($s(2)),
        xs:double($f),xs:float($a),xs:double(true()),xs:float(false()),
        try { xs:integer($a) } catch err:FOCA0002 {"special"},
        try { xs:decimal($f) } catch err:FOCA0002 {"special"},
        try { xs:float($s(2)) } catch err:FORG0001 {"invalid"},
        xs:double([[$a]]), [(),$a] castable as xs:double, [map{}] castable as xs:float?,
        try { xs:double([map{}]) } catch err:FOTY0013 {"function"}) ! string(.)''',
        [['1.00000005960464477539062500000000001','-NaN'],
         ['1.000000059604644775390625','+INF'],['-1.00000005960464477539062500000000001','1e'],
         ['5e-324','0x1'],['-0',' +.5e+4 '],['NaN','Infinity'],['+INF','1 2'],
         ['3.40282356779733661637539395458142568448E38','1e9999'],['1.0000000000000002','1e-9999'],
         ['1.2345678901234567E100','.']])
    compare(work,'positions-and-atoms',BIND+"""
let $a:=xs:double($s(1)), $b:=xs:float($s(2)), $n:=<n>{$s(3)}</n>
return (substring('abcd',$a,$b),substring('abcd',$a),subsequence(1 to 5,$a,$b),
        $n + 0, +$n, data($n) instance of xs:untypedAtomic,
        sum(($n,$n)), min(($n,$n)), [[$n]]+1,
        $n = xs:decimal('0.1'), $n = xs:float('0.1'), $n = xs:double('0.1'),
        atomic-equal($b,$a),atomic-equal(-0e0,0)) ! string(.)""",
        [['NaN','INF','0.1'],['-INF','INF','1e-1'],['1.5','2.5','-1'],
         ['-INF','2','2'],['2','INF','0.1'],['INF','NaN','4'],['-2','4','3']])
    compare(work,'integer-subtypes',BIND+"""
let $b:=xs:byte($s(1)), $u:=xs:unsignedLong($s(2))
return ($b instance of xs:int,$b instance of xs:unsignedByte,$u instance of xs:nonNegativeInteger,
        ($b+1) instance of xs:byte,abs($b) instance of xs:byte,(+$b) instance of xs:byte,
        xs:integer($b) instance of xs:byte, sum($b) instance of xs:byte,min($b) instance of xs:byte,
        round($b) instance of xs:byte,$u idiv xs:float('2'),$s(2) castable as xs:unsignedShort,
        $s(2) castable as xs:byte,try {xs:unsignedByte(xs:double($s(2)))} catch err:FORG0001 {"range"},
        xs:unsignedShort(40) instance of xs:unsignedInt) ! string(.)""",
        [['-128','18446744073709551615'],['127','65535'],['2','0'],['0','256']])
    compare(work,'binary-exact',BIND+'''
let $d:=xs:double($s(1)), $b:=xs:double($s(2)), $n:=xs:decimal($s(3))
return ($d eq $n,$d lt $n,compare($d,$n),map:contains(map{$d:1},$n),
        try {$d idiv $b} catch err:FOAR0001 {"zero"} catch err:FOAR0002 {"special"},
        floor($d),ceiling($d),round($d),round-half-to-even($d),round($d,2,'away-from-zero')) ! string(.)''',
        [['0.1','0.01','0.1'],['9007199254740992','3','9007199254740993'],
         ['-2.5','2','-2.5'],['-0.1','INF','0'],['INF','-0','0'],
         ['NaN','4','0'],['0.01','0.1','0.01']])

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:suite(Path(tmp))
