"""Finite decimal operations on a signed integer coefficient and unsigned scale."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (DEC, INT, NEG, WIDE, FLOAT, DOUBLE, floating, add1, both, box, data, each, either,
                       eq, field, require, result, vector_space)
from .integers import numeric as integer_kind

Z, ONE = lit(0), lit(1)

def number_kind(kind):
    return either(floating(kind),either(integer_kind(kind),eq(kind,lit(DEC))))

def register(compiler):
    helper=compiler.helper
    zero=compiler.atomic_constant(INT,0)
    def decimal(b,c,s):return box(b,DEC,b.record([c,s]))
    def zero_int(it):return both(eq(read(it),lit(INT)),eq(data(it),Z))

    b=helper('makeDecimal',['coeff','scale'])
    c,s=reg('coeff'),reg('scale')
    simple=b.branch(either(op('not',s),zero_int(c)))
    result(simple,decimal(simple,c,Z))
    digits=b.bind(call('magnitude',c));end=b.bind(read(digits))
    trim=b.child(node('while',both(s,eq(read(digits,end),lit(48)))))
    trim.set(s,op('sub',s,ONE));trim.set(end,op('sub',end,ONE))
    shorter=b.branch(op('ne',end,read(digits)))
    shorter.set(c,call('fromDigits',call('slice',digits,Z,end),eq(read(c),lit(NEG))))
    result(b,decimal(b,c,s))

    b=helper('parseDecimal',['raw'])
    text=b.bind(call('normalize',reg('raw')));result(b.branch(op('not',read(text))),Z)
    ch=element(text,Z);neg=b.bind(eq(ch,lit(45)));start=b.bind(either(neg,eq(ch,lit(43))))
    digits=vector_space(b,read(text));count=b.bind(Z);dot=b.bind(Z);scale=b.bind(Z)
    def parse(bb,i):
        at=op('add',start,i);ch=bb.bind(element(text,at))
        point=bb.branch(eq(ch,lit(46)));result(point.branch(dot),Z);point.set(dot,ONE)
        part=point.child(node('else'));result(part.branch(either(op('lt',ch,lit(48)),op('gt',ch,lit(57)))),Z)
        part.set(count,add1(count));part.write(digits,count,ch);part.set(scale,op('add',scale,dot))
    b.loop(op('sub',read(text),start),parse);result(b.branch(op('not',count)),Z)
    b.write(digits,Z,count);result(b,call('makeDecimal',call('fromDigits',digits,neg),scale))

    b=helper('decimalText',['payload']);p=reg('payload');c=b.bind(read(p));s=b.bind(data(p))
    result(b.branch(op('not',s)),call('itemText',c))
    digits=b.bind(call('magnitude',c));n=b.bind(read(digits));neg=b.bind(eq(read(c),lit(NEG)))
    whole=b.bind(ONE);b.branch(op('gt',n,s)).set(whole,op('sub',n,s))
    length=b.bind(op('add',op('add',whole,s),add1(neg)));text=vector_space(b,length)
    b.branch(neg).write(text,ONE,lit(45));dot=b.bind(add1(op('add',neg,whole)))
    b.loop(op('add',whole,s),lambda bb,i:bb.write(text,add1(op('add',neg,i)),lit(48)))
    b.write(text,dot,lit(46))
    def put(bb,ch,i):
        pos=bb.bind(op('sub',length,op('sub',op('sub',n,ONE),i)))
        bb.branch(op('le',pos,dot)).set(pos,op('sub',pos,ONE));bb.write(text,pos,ch)
    each(b,digits,put);result(b,text)

    b=helper('shiftDigits',['coeff','places']);c,s=reg('coeff'),reg('places')
    result(b.branch(either(op('not',s),zero_int(c))),c)
    digits=b.bind(call('magnitude',c));n=b.bind(read(digits));out=vector_space(b,op('add',n,s))
    b.body.append(node('copy-words',out,digits,n))
    b.loop(s,lambda bb,i:bb.write(out,add1(op('add',n,i)),lit(48)))
    result(b,call('fromDigits',out,eq(read(c),lit(NEG))))

    b=helper('decimalQuotient',['a','sa','d','sd']);a,sa,d,sd=map(reg,['a','sa','d','sd'])
    require(b,op('not',zero_int(d)),'FOAR0001')
    empty=b.branch(zero_int(a));result(empty,decimal(empty,zero,Z))
    x=b.bind(call('magnitude',a));y=b.bind(call('magnitude',d));lx=b.bind(read(x));ly=b.bind(read(y))
    # SXML's default division context uses at least 34 significant digits.
    precision=b.bind(op('add',lx,ly));b.branch(op('lt',precision,lit(34))).set(precision,lit(34))
    b.branch(op('gt',precision,lit(10000))).set(precision,lit(10000))
    # Pad the dividend for a guard digit. A negative shift can occur only
    # beyond the configured digit limit.
    lhs=b.bind(op('add',add1(precision),ly))
    require(b,op('ge',lhs,lx),'FOAR0002')
    places=b.bind(op('sub',lhs,lx))
    padded=b.bind(call('magnitude',call('shiftDigits',a,places)))
    q=b.bind(call('divDigits',padded,y,Z))
    cut=b.bind(op('sub',read(q),precision));guard=b.bind(element(q,precision))
    last=b.bind(read(q,precision));up=b.bind(op('gt',guard,lit(53)))
    tie=b.branch(eq(guard,lit(53)));tie.set(up,op('mod',last,lit(2)))
    def tail(bb,i):
        bb.branch(op('ne',element(q,op('add',add1(precision),i)),lit(48))).set(up,ONE)
    tie.loop(op('sub',cut,ONE),tail)
    check=tie.branch(op('not',up))
    rem=check.bind(call('divDigits',padded,y,ONE));check.set(up,op('not',call('string_eq',rem,compiler.string('0'))))
    head=b.bind(call('slice',q,Z,precision))
    b.branch(up).set(head,call('addDigits',head,compiler.string('1')))
    coeff=b.bind(call('fromDigits',head,op('ne',eq(read(a),lit(NEG)),eq(read(d),lit(NEG)))))
    left=b.bind(op('add',places,sa));right=b.bind(op('add',cut,sd))
    more=b.branch(op('lt',left,right))
    result(more,decimal(more,more.bind(call('shiftDigits',coeff,op('sub',right,left))),Z))
    result(b,call('makeDecimal',coeff,op('sub',left,right)))

    # Operations 0..4 share the integer opcode mapping. 5 is decimal div,
    # 6 returns a raw three-way comparison code.
    b=helper('numberOp',['kind','a','d']);kind,a,d=map(reg,['kind','a','d'])
    ka,kd=b.bind(read(a)),b.bind(read(d));require(b,both(number_kind(ka),number_kind(kd)))
    if compiler.floats:
        fp=b.branch(either(floating(ka),floating(kd)));result(fp,call('floatingOp',kind,a,d))
    ints=b.branch(both(op('ne',kind,lit(5)),both(integer_kind(ka),integer_kind(kd))))
    result(ints.branch(eq(kind,lit(6))),call('integerOrder',a,d));result(ints,call('integerOp',kind,a,d))
    def parts(it,k):
        scale=b.bind(Z);coeff=b.bind(it);dec=b.branch(eq(k,lit(DEC)))
        dec.set(scale,data(data(it)));dec.set(coeff,read(data(it)));return coeff,scale
    x,s=parts(a,ka);y,t=parts(d,kd)
    result(b.branch(eq(kind,lit(5))),call('decimalQuotient',x,s,y,t))
    times=b.branch(eq(kind,lit(2)))
    result(times,call('makeDecimal',call('integerOp',kind,x,y),op('add',s,t)))
    scale=b.bind(s);b.branch(op('gt',t,s)).set(scale,t)
    x=b.bind(call('shiftDigits',x,op('sub',scale,s)));y=b.bind(call('shiftDigits',y,op('sub',scale,t)))
    result(b.branch(eq(kind,lit(6))),call('integerOrder',x,y))
    answer=b.bind(call('integerOp',kind,x,y))
    result(b.branch(eq(kind,lit(3))),answer);result(b,call('makeDecimal',answer,scale))

# These mode numbers are private to the checked word IR.
MODES=('floor','ceiling','toward-zero','away-from-zero','half-to-floor','half-to-ceiling',
       'half-toward-zero','half-away-from-zero','half-to-even')

def rounding(c):
    b=c.helper('roundNumber',['item','precision','mode']);item,prec,mode=map(reg,['item','precision','mode'])
    require(b,number_kind(read(item)));require(b,integer_kind(read(prec)))
    if c.floats:
        fp=b.branch(floating(read(item)));cl=fp.bind(op('fp-calc',Z,lit(9),data(item),Z))
        result(fp.branch(cl),item)
        units=fp.branch(both(eq(read(prec),lit(INT)),eq(data(prec),Z)))
        p=units.bind(op('fp-calc',eq(read(item),lit(FLOAT)),lit(15),data(item),mode))
        result(units,units.record([read(item),p]))
        dec=fp.bind(call('floatDecimal',item,lit(2)))
        rounded=fp.bind(call('roundNumber',dec,prec,mode))
        answer=fp.bind(call('toFloating',read(item),rounded))
        zero=fp.branch(both(eq(op('fp-calc',Z,lit(9),data(answer),Z),ONE),op('fp-calc',Z,lit(11),data(item),Z)))
        result(zero,zero.record([read(item),op('fp-calc',eq(read(item),lit(FLOAT)),lit(7),data(answer),Z)]))
        result(fp,answer)
    coeff=b.bind(item);scale=b.bind(Z);dec=b.branch(eq(read(item),lit(DEC)))
    dec.set(coeff,read(data(item)));dec.set(scale,data(data(item)))
    # Zero and a finer grid are identity operations, including huge positive precisions.
    result(b.branch(both(eq(read(coeff),lit(INT)),eq(data(coeff),Z))),item)
    result(b.branch(eq(read(prec),lit(WIDE))),item)
    positive=eq(read(prec),lit(INT))
    result(b.branch(both(positive,op('ge',data(prec),scale))),item)
    mag=b.bind(call('magnitude',coeff));n=b.bind(read(mag))
    neg=b.bind(eq(read(coeff),lit(NEG)));places=b.bind(Z);cut=b.bind(Z)
    finer=b.branch(positive);finer.set(cut,op('sub',scale,data(prec)))
    coarser=finer.child(node('else'));p=coarser.bind(call('fromDigits',data(prec),Z))
    # A grid beyond the configured decimal limit still rounds to zero for
    # nearest and toward-zero modes. A nonzero multiple exceeds that limit.
    too_large=coarser.branch(either(eq(read(p),lit(WIDE)),op('gt',data(p),lit(10000))))
    outward=either(eq(mode,lit(3)),either(both(eq(mode,Z),neg),both(eq(mode,ONE),op('not',neg))))
    require(too_large,op('not',outward),'FOAR0002')
    zero=c.atomic_constant(INT,0);result(too_large.branch(eq(read(item),lit(DEC))),call('makeDecimal',zero,Z))
    result(too_large,zero)
    coarser.set(places,data(p));coarser.set(cut,op('add',scale,places))
    kept=b.bind(Z);b.branch(op('gt',n,cut)).set(kept,op('sub',n,cut))
    head=b.bind(c.string('0'));b.branch(kept).set(head,call('slice',mag,Z,kept))
    guard=b.bind(Z);b.branch(op('le',cut,n)).set(guard,op('sub',element(mag,kept),lit(48)))
    tail=b.bind(Z)
    # Need whether there is a nonzero digit after the guard. If the grid
    # exceeds the coefficient width, every coefficient digit follows it.
    start=b.bind(kept);b.branch(op('le',cut,n)).set(start,add1(kept))
    def after(bb,i):
        hit=bb.branch(op('ne',element(mag,op('add',start,i)),lit(48)))
        hit.set(tail,ONE);hit.body.append(node('break'))
    b.loop(op('sub',n,start),after)
    nonexact=either(guard,tail)
    inc=b.bind(both(nonexact,outward))
    nearest=b.branch(op('ge',mode,lit(4)));nearest.set(inc,op('gt',guard,lit(5)))
    tie=nearest.branch(eq(guard,lit(5)))
    odd=op('mod',read(head,read(head)),lit(2))
    away=either(both(eq(mode,lit(4)),neg),either(both(eq(mode,lit(5)),op('not',neg)),
                 either(eq(mode,lit(7)),both(eq(mode,lit(8)),odd))))
    tie.set(inc,either(tail,away))
    b.branch(inc).set(head,call('addDigits',head,c.string('1')))
    val=b.bind(call('fromDigits',head,neg))
    b.branch(places).set(val,call('shiftDigits',val,places))
    decimal=b.branch(eq(read(item),lit(DEC)));new_scale=decimal.bind(Z);decimal.branch(positive).set(new_scale,data(prec))
    result(decimal,call('makeDecimal',val,new_scale));result(b,val)
