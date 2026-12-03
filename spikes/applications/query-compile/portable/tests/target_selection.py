"""Check target selection, exact fallback and Unicode scalar order on each backend."""
from pathlib import Path
import tempfile

from check import COMPILER, TEST, execute, targets

def suite(work):
    out=work/'build'
    (work/'app.xml').write_text(
        '<application><interface entry="run"><function name="run" params="array:string" '
        'result="seq:string"/></interface><query source="main.xq"/></application>')
    (work/'main.xq').write_text('''declare variable $s as array(*) external;
let $n := xs:integer($s(1)), $a := $s(2), $b := $s(3)
let $cp := "http://www.w3.org/2005/xpath-functions/collation/codepoint"
return ($n idiv 128, $n mod 128, $n idiv 1, $n mod 2147483648,
        compare($a,$b,$cp), starts-with($a,$b,$cp), substring-after($a,$b,$cp),
        empty(compare((),$b)), empty(() idiv 128),
        try { $n idiv 0 } catch err:FOAR0001 { "zero" },
        try { compare($a,$b,"urn:unavailable") } catch err:FOCH0002 { "collation" }) ! string(.)''')
    report=execute([COMPILER/'compile',work/'app.xml','--frontend','checked',
                    '--target','all','--out',out,'--explain'],text=True)
    for choice in ('uint32_t span comparison','Uint32Array span comparison','unsigned right shift','low-bit mask',
                   'Uint32Array.copyWithin','freestanding word copy'):
        assert choice in report,report
    execute(['cc','-I',out,TEST/'native.c',out/'libapp.a','-o',out/'native'])
    cases=[(2**32-1,'\U00010000','\ue000'),(2**32,'\ue000','\U00010000'),(-129,'x猫','x'),
           (-(10**45+3),'猫','x猫'),(10**45+3,'',''),(0,'','x'),(128,'abc','ab')]
    rows=targets(out,[[str(n),a,b] for n,a,b in cases])
    for (n,a,b),row in zip(cases,rows,strict=True):
        q=(abs(n)//128)*(-1 if n<0 else 1)
        rem=(abs(n)%(2**31))*(-1 if n<0 else 1)
        suffix=a.partition(b)[2] if b else a
        expected=[str(i) for i in [q,n-q*128,n,rem,(a>b)-(a<b)]]
        assert row==expected+[str(a.startswith(b)).lower(),suffix,'true','true','zero','collation'],row
    print(f'{len(rows)} integer, comparison, string-function and error cases passed on C, JS and Wasm')

def automatic_frontend(work):
    out=work/'auto'
    (work/'app.xml').write_text(
        '<application><interface entry="run"><function name="run" params="string" '
        'result="bool"/></interface><query source="prefix.xqm"/></application>')
    (work/'prefix.xqm').write_text(
        'module namespace p="urn:test:prefix"; declare function p:run($s as xs:string) as xs:boolean '
        '{ starts-with($s,"猫","http://www.w3.org/2005/xpath-functions/collation/codepoint") };')
    report=execute([COMPILER/'compile',work/'app.xml','--target','all','--out',out,'--explain'],text=True)
    assert 'SXML checked semantic IR' in report
    execute(['cc','-I',out,TEST/'native.c',out/'libapp.a','-o',out/'native'])
    assert targets(out,['猫a','a猫',''])==[True,False,False]

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        suite(Path(tmp))
        automatic_frontend(Path(tmp))
