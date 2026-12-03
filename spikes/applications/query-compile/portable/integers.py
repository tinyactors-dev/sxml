"""Word-IR lowering for exact signed integers. Large magnitudes are decimal
digits in display order, so conversion to the public string layout is free.
Unsigned words stay inline and use native arithmetic whenever it fits."""
from .ir import lit, reg, op, call, read, element, node
from .semantic import (INT, STR, data, eq, both, either, add1, require, result,
                       box, vector_space, each)

WIDE, NEG = 9, 10
BASE = lit(10)
ZERO = lit(0)
MAX = lit(4294967295)

def numeric(k):
    return either(eq(k,lit(INT)),either(eq(k,lit(WIDE)),eq(k,lit(NEG))))

def digit(s,i):return op('sub',element(s,i),lit(48))
def char(v):return op('add',v,lit(48))
def minus1(v):return op('sub',v,lit(1))
def new(compiler):
    helper=compiler.helper
    b=helper('magnitude',['it']);it=reg('it')
    require(b,numeric(read(it)))
    result(b.branch(eq(read(it),lit(INT))),call('intText',data(it)))
    result(b,data(it))

    b=helper('unsignedOrder',['x','y']);x,y=reg('x'),reg('y')
    result(b.branch(op('ne',read(x),read(y))),op('mul',lit(2),op('gt',read(x),read(y))))
    result(b,call('strCompare',x,y))

    b=helper('integerOrder',['x','y'])
    x,y=reg('x'),reg('y');nx,ny=eq(read(x),lit(NEG)),eq(read(y),lit(NEG))
    small=b.branch(both(eq(read(x),lit(INT)),eq(read(y),lit(INT))))
    result(small,op('add',op('ge',data(x),data(y)),op('gt',data(x),data(y))))
    result(b.branch(op('ne',nx,ny)),op('mul',lit(2),ny))
    left=b.bind(call('magnitude',x));right=b.bind(call('magnitude',y))
    order=b.bind(call('unsignedOrder',left,right))
    result(b.branch(nx),op('sub',lit(2),order));result(b,order)

    b=helper('trimDigits',['s']);s=reg('s');i=b.bind(ZERO)
    loop=b.child(node('while',op('lt',add1(i),read(s))))
    loop.branch(op('ne',element(s,i),lit(48))).body.append(node('break'));loop.set(i,add1(i))
    result(b.branch(i),call('slice',s,i,op('sub',read(s),i)));result(b,s)

    b=helper('fromDigits',['str','negative']);s=b.bind(call('trimDigits',reg('str')))
    n=reg('negative')
    zero=b.branch(both(eq(read(s),lit(1)),eq(element(s,ZERO),lit(48))));result(zero,box(zero,INT,ZERO))
    neg=b.branch(n);result(neg,box(neg,NEG,s))
    fits=b.branch(op('le',call('unsignedOrder',s,compiler.string('4294967295')),lit(1)))
    word=fits.bind(ZERO)
    fits.loop(read(s),lambda bb,i:bb.set(word,op('add',op('mul',word,BASE),digit(s,i))))
    result(fits,box(fits,INT,word));result(b,box(b,WIDE,s))

    # The least significant positions are visited first. Inputs can be read
    # directly in their canonical layout without a reversed temporary copy.
    for subtract in (False,True):
        b=helper('subDigits' if subtract else 'addDigits',['a','c'])
        a,c=reg('a'),reg('c');n=b.bind(read(a));b.branch(op('gt',read(c),n)).set(n,read(c))
        out=vector_space(b,add1(n));carry=b.bind(ZERO)
        def column(bb,i):
            x=bb.bind(ZERO);y=bb.bind(ZERO)
            bb.branch(op('lt',i,read(a))).set(x,op('sub',read(a,op('sub',read(a),i)),lit(48)))
            bb.branch(op('lt',i,read(c))).set(y,op('sub',read(c,op('sub',read(c),i)),lit(48)))
            if subtract:
                v=bb.bind(op('sub',op('add',x,BASE),op('add',y,carry)))
                bb.set(carry,op('lt',v,BASE))
            else:
                v=bb.bind(op('add',x,op('add',y,carry)));bb.set(carry,op('div',v,BASE))
            bb.write(out,op('sub',add1(n),i),char(op('mod',v,BASE)))
        b.loop(n,column);b.write(out,lit(1),char(carry))
        result(b,call('trimDigits',out))

    b=helper('mulDigits',['a','c']);a,c=reg('a'),reg('c')
    length=b.bind(op('add',read(a),read(c)));out=vector_space(b,length)
    b.loop(length,lambda bb,i:bb.write(out,add1(i),lit(48)))
    def row(bb,i):
        carry=bb.bind(ZERO);x=bb.bind(op('sub',read(a,op('sub',read(a),i)),lit(48)))
        def product(cc,j):
            place=cc.bind(op('sub',length,op('add',i,j)))
            y=op('sub',read(c,op('sub',read(c),j)),lit(48))
            v=cc.bind(op('add',op('mul',x,y),op('add',op('sub',read(out,place),lit(48)),carry)))
            cc.write(out,place,char(op('mod',v,BASE)));cc.set(carry,op('div',v,BASE))
        bb.loop(read(c),product);bb.write(out,op('sub',op('sub',length,i),read(c)),char(carry))
    b.loop(read(a),row);result(b,call('trimDigits',out))

    b=helper('divDigits',['a','c','remainder']);a,c=reg('a'),reg('c')
    rem=b.bind(compiler.string('0'));quot=vector_space(b,read(a))
    def divide(bb,i):
        work=vector_space(bb,add1(read(rem)))
        each(bb,rem,lambda ccc,v,j:ccc.write(work,add1(j),v))
        bb.write(work,read(work),element(a,i));bb.set(rem,call('trimDigits',work))
        d=bb.bind(ZERO);loop=bb.child(node('while',op('ge',call('unsignedOrder',rem,c),lit(1))))
        loop.set(rem,call('subDigits',rem,c));loop.set(d,add1(d))
        bb.write(quot,add1(i),char(d))
    b.loop(read(a),divide);result(b.branch(reg('remainder')),rem);result(b,call('trimDigits',quot))

    b=helper('integerOp',['op','a','c']);k,a,c=reg('op'),reg('a'),reg('c')
    require(b,both(numeric(read(a)),numeric(read(c))))
    x,y=data(a),data(c)
    small=b.branch(both(eq(read(a),lit(INT)),eq(read(c),lit(INT))))
    def immediate(bb,test,operation):
        hit=bb.branch(test);result(hit,box(hit,INT,op(operation,x,y)))
    immediate(small,both(eq(k,ZERO),op('le',x,op('sub',MAX,y))),'add')
    immediate(small,both(eq(k,lit(1)),op('ge',x,y)),'sub')
    mul=small.branch(eq(k,lit(2)))
    zero=mul.branch(op('not',y));result(zero,box(zero,INT,ZERO))
    immediate(mul,op('le',x,op('div',MAX,y)),'mul')
    division=b.branch(op('ge',k,lit(3)))
    require(division,op('not',both(eq(read(c),lit(INT)),eq(y,ZERO))),'FOAR0001')
    short=division.branch(both(eq(read(a),lit(INT)),eq(read(c),lit(INT))))
    immediate(short,eq(k,lit(3)),'div');immediate(short,eq(k,lit(4)),'mod')

    x=b.bind(call('magnitude',a));y=b.bind(call('magnitude',c))
    nx=b.bind(eq(read(a),lit(NEG)));ny=b.bind(eq(read(c),lit(NEG)))
    multiple=b.branch(eq(k,lit(2)));result(multiple,call('fromDigits',call('mulDigits',x,y),op('ne',nx,ny)))
    div=b.branch(op('ge',k,lit(3)));mod=eq(k,lit(4));sign=div.bind(op('ne',nx,ny));div.branch(mod).set(sign,nx)
    result(div,call('fromDigits',call('divDigits',x,y,mod),sign))
    b.branch(eq(k,lit(1))).set(ny,op('not',ny))
    result(b.branch(eq(nx,ny)),call('fromDigits',call('addDigits',x,y),nx))
    result(b.branch(op('ge',call('unsignedOrder',x,y),lit(1))),call('fromDigits',call('subDigits',x,y),nx))
    result(b,call('fromDigits',call('subDigits',y,x),ny))

    b=helper('parseInteger',['str']);s=b.bind(call('normalize',reg('str')))
    result(b.branch(op('not',read(s))),ZERO)
    c=element(s,ZERO);negative=b.bind(eq(c,lit(45)));offset=b.bind(either(negative,eq(c,lit(43))))
    result(b.branch(eq(offset,read(s))),ZERO)
    text=b.bind(call('slice',s,offset,op('sub',read(s),offset)))
    def valid(bb,ch,i):
        result(bb.branch(either(op('lt',ch,lit(48)),op('gt',ch,lit(57)))),ZERO)
    each(b,text,valid);result(b,call('fromDigits',text,negative))
