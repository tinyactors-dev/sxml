"""Generate UAX #15 from the tables of the SXML build linked to the frontend."""
from pathlib import Path
import subprocess
from .ir import call, element, lit, node, op, read, reg
from .semantic import (add1, both, builder, each, either, eq, finish, push, result, vector_space)

Z,ONE=lit(0),lit(1)
def within(v,lo,count):return both(op('ge',v,lit(lo)),op('lt',v,lit(lo+count)))

def register(c):
    if getattr(c,'normalization_registered',False):return
    c.normalization_registered=True
    exe=Path(__file__).resolve().parents[1]/'build/frontend'
    rows=subprocess.check_output([exe,'--normalization-data'],text=True).splitlines()
    tables={}
    for row in rows:
        key,*values=row.split();tables[key]=c.constant_words(list(map(int,values)))
    b=c.helper('combiningClass',['ch']);ch=reg('ch');table=tables['classes']
    result(b.branch(op('lt',ch,lit(0x300))),Z)
    lo=b.bind(Z);hi=b.bind(read(table));loop=b.child(node('while',op('gt',op('sub',hi,lo),ONE)))
    mid=loop.bind(op('add',lo,op('div',op('sub',hi,lo),lit(2))))
    yes=loop.branch(op('le',op('div',element(table,mid),lit(256)),ch))
    yes.set(lo,mid);yes.child(node('else')).set(hi,mid)
    result(b,op('mod',element(table,lo),lit(256)))

    # Find a row in a sorted fixed-width table. Offset zero is the length
    # cell, hence available as the missing sentinel. Rows begin at word one.
    def find_row(b,table,stride,key,second=None):
        low=b.bind(Z);high=b.bind(op('div',read(table),lit(stride)))
        loop=b.child(node('while',op('lt',low,high)))
        mid=loop.bind(op('add',low,op('div',op('sub',high,low),lit(2))))
        def key_at(bb,row):
            off=bb.bind(op('mul',row,lit(stride)))
            return off,bb.bind(element(table,off))
        off,x=key_at(loop,mid);less=op('lt',x,key)
        if second is not None:less=either(less,both(eq(x,key),op('lt',element(table,add1(off)),second)))
        left=loop.branch(less);left.set(low,add1(mid));left.child(node('else')).set(high,mid)
        row=b.bind(Z);check=b.branch(op('lt',low,op('div',read(table),lit(stride))))
        off,x=key_at(check,low);match=eq(x,key)
        if second is not None:match=both(match,eq(element(table,add1(off)),second))
        check.branch(match).set(row,add1(off));return row

    b=c.helper('decomposition',['table','ch']);table,ch=reg('table'),reg('ch')
    row=find_row(b,table,2,ch);result(b.branch(row),element(table,row));result(b,Z)
    b=c.helper('primaryComposite',['a','d']);a,d=reg('a'),reg('d')
    syllable=0xac00;L=0x1100;V=0x1161;T=0x11a7
    hangul=b.branch(both(within(a,L,19),within(d,V,21)))
    lead=hangul.bind(op('add',op('mul',op('sub',a,lit(L)),lit(21)),op('sub',d,lit(V))))
    result(hangul,op('add',lit(syllable),op('mul',lead,lit(28))))
    hangul=b.branch(both(within(a,syllable,11172),within(d,T+1,27)))
    result(hangul.branch(eq(op('mod',op('sub',a,lit(syllable)),lit(28)),Z)),op('add',a,op('sub',d,lit(T))))
    table=tables['pairs'];row=find_row(b,table,3,a,d)
    result(b.branch(row),read(table,op('add',row,lit(2))));result(b,Z)

    b=c.helper('unicodeNormalize',['text','form']);text,form=reg('text'),reg('form')
    # 0 preserves input, 1..5 are NFC, NFD, NFKC, NFKD, FULLY-NORMALIZED.
    result(b.branch(either(op('not',form),op('not',read(text)))),text)
    out=builder(b);first=element(text,Z);fully=b.branch(eq(form,lit(5)))
    composing=either(call('combiningClass',first),either(within(first,V,21),within(first,T+1,27)))
    extra=find_row(fully,tables['starters'],1,first)
    push(fully.branch(either(composing,extra)),out,lit(32))
    def decompose(bb,ch,i):
        h=bb.branch(within(ch,syllable,11172));idx=h.bind(op('sub',ch,lit(syllable)))
        push(h,out,op('add',lit(L),op('div',idx,lit(588))))
        push(h,out,op('add',lit(V),op('mod',op('div',idx,lit(28)),lit(21))))
        trail=h.bind(op('mod',idx,lit(28)));push(h.branch(trail),out,op('add',lit(T),trail))
        other=h.child(node('else'));v=other.bind(Z)
        other.branch(within(form,3,2)).set(v,call('decomposition',tables['compatibility'],ch))
        other.branch(op('not',v)).set(v,call('decomposition',tables['canonical'],ch))
        split=other.branch(v);idx=split.bind(op('div',v,lit(32)))
        split.loop(op('mod',v,lit(32)),lambda cc,j:push(cc,out,element(tables['values'],op('add',idx,j))))
        push(split.child(node('else')),out,ch)
    each(b,text,decompose);seq=finish(b,out)
    # Stable canonical ordering within each starter run.
    def order(bb,ch,i):
        cc=bb.bind(call('combiningClass',ch));mark=bb.branch(cc);j=mark.bind(i)
        scan=mark.child(node('while',j));prev=scan.bind(read(seq,j))
        scan.branch(op('le',call('combiningClass',prev),cc)).body.append(node('break'))
        scan.write(seq,add1(j),prev);scan.set(j,op('sub',j,ONE));mark.write(seq,add1(j),ch)
    each(b,seq,order)
    result(b.branch(either(eq(form,lit(2)),eq(form,lit(4)))),seq)
    starter=b.bind(ONE);length=b.bind(ONE);last=b.bind(call('combiningClass',element(seq,Z)))
    b.branch(last).set(last,lit(256))
    def compose(bb,i):
        ch=bb.bind(element(seq,add1(i)));cc=bb.bind(call('combiningClass',ch));composite=bb.bind(Z)
        bb.branch(either(op('lt',last,cc),op('not',last))).set(composite,call('primaryComposite',read(seq,starter),ch))
        merged=bb.branch(composite);merged.write(seq,starter,composite)
        rest=merged.child(node('else'));rest.set(length,add1(length));rest.write(seq,length,ch)
        rest.set(last,cc);rest.branch(op('not',cc)).set(starter,length)
    b.loop(op('sub',read(seq),ONE),compose);b.write(seq,Z,length);result(b,seq)
