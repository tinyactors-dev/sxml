"""Checked computed comment and processing-instruction constructors."""
from .ir import call, element, lit, node, op, read
from .semantic import (COMMENT, PI, STR, UNTYPED, add1, append, both, builder, data,
                       each, either, eq, finish, push, require, single)

def ncname(b,name,error):
    require(b,read(name),error)
    # XML 1.0 Fifth Edition, Namespaces in XML NCNameStartChar and NCNameChar.
    start_ranges=((65,90),(97,122),(0xc0,0xd6),(0xd8,0xf6),(0xf8,0x2ff),(0x370,0x37d),
                  (0x37f,0x1fff),(0x200c,0x200d),(0x2070,0x218f),(0x2c00,0x2fef),(0x3001,0xd7ff),
                  (0xf900,0xfdcf),(0xfdf0,0xfffd),(0x10000,0xeffff))
    def valid(bb,ch,i):
        def between(lo,hi):return both(op('ge',ch,lit(lo)),op('le',ch,lit(hi)))
        start=eq(ch,lit(95))
        for lo,hi in start_ranges:start=either(start,between(lo,hi))
        extra=either(between(45,46),either(between(48,57),either(eq(ch,lit(0xb7)),either(between(0x300,0x36f),between(0x203f,0x2040)))))
        require(bb,either(start,both(i,extra)),error)
    each(b,name,valid)

def construct(c,n,env,b):
    kind=COMMENT if n.tag=='comment_constructor' else PI
    name=c.empty_string
    if kind==PI:
        it=single(b,c.atom(n[0],env,b));require(b,either(eq(read(it),lit(STR)),eq(read(it),lit(UNTYPED))))
        name=b.bind(call('normalize',data(it)))
        ncname(b,name,'XQDY0041');require(b,op('not',call('string_eq',call('asciiFold',name),c.string('xml'))),'XQDY0064')
    seq=c.atom(n[1],env,b);buf=builder(b)
    def join(bb,it,i):
        push(bb.branch(i),buf,lit(32));append(bb,buf,bb.bind(call('itemText',it)))
    each(b,seq,join);text=finish(b,buf)
    end=c.string('--' if kind==COMMENT else '?>')
    def validate(bb,i):require(bb,op('not',call('slice_eq',text,i,end)),'XQDY0072' if kind==COMMENT else 'XQDY0026')
    b.loop(read(text),validate)
    if kind==COMMENT:require(b,op('not',both(read(text),eq(read(text,read(text)),lit(45)))),'XQDY0072')
    else:
        pos=b.bind(lit(0));scan=b.child(node('while',op('lt',pos,read(text))));ch=scan.bind(element(text,pos))
        ws=either(eq(ch,lit(32)),either(eq(ch,lit(13)),both(op('ge',ch,lit(9)),op('le',ch,lit(10)))))
        scan.branch(op('not',ws)).body.append(node('break'));scan.set(pos,add1(pos))
        text=b.bind(call('slice',text,pos,op('sub',read(text),pos)))
    return c.assemble(b,kind,False,name,c.empty_string,text,c.empty)
