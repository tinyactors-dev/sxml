"""Checked numeric semantics around the target's binary32/binary64 instructions."""
from .ir import call, lit, op, read, reg
from .semantic import (BOOL, DEC, DOUBLE, FLOAT, INT, NEG, STR, UNTYPED, WIDE,
                       both, data, xs_string, either, eq, floating, require, result)

Z, ONE = lit(0), lit(1)

def classify(item):
    return op('fp-calc',Z,lit(9),data(item),Z)

def nan(item):
    return both(floating(read(item)),eq(classify(item),lit(3)))

def register(c):
    b=c.helper('toFloating',['kind','item'])
    tag,it=reg('kind'),reg('item')
    k=b.bind(read(it));v=b.bind(data(it));single=eq(tag,lit(FLOAT))
    result(b.branch(eq(k,tag)),it)
    p=b.bind(Z)
    b.branch(floating(k)).set(p,op('fp-calc',single,lit(8),v,Z))
    b.branch(either(eq(k,lit(INT)),eq(k,lit(BOOL)))).set(p,op('fp-calc',single,lit(12),v,Z))
    text=b.branch(either(eq(k,lit(DEC)),either(eq(k,lit(WIDE)),eq(k,lit(NEG)))))
    text.set(p,op('fp-parse',single,call('itemText',it)))
    b.branch(either(xs_string(k),eq(k,lit(UNTYPED)))).set(p,op('fp-parse',single,v))
    result(b.branch(op('not',p)),Z);result(b,b.record([tag,p]))

    b=c.helper('floatDecimal',['item','form']);it=reg('item')
    text=b.bind(op('fp-text',eq(read(it),lit(FLOAT)),data(it),reg('form')))
    result(b,call('parseDecimal',text))

    # Mixed comparison is exact in XPath 4.0, unlike arithmetic promotion.
    # Return 3 for unordered. Callers that need a total order handle NaN.
    b=c.helper('floatOrder',['left','right']);left,right=reg('left'),reg('right')
    both_fp=b.branch(both(floating(read(left)),floating(read(right))))
    result(both_fp,op('fp-calc',Z,lit(6),data(left),data(right)))
    for item,reverse in ((left,False),(right,True)):
        fp=b.branch(floating(read(item)));cl=fp.bind(classify(item))
        result(fp.branch(eq(cl,lit(3))),lit(3))
        inf=fp.branch(eq(cl,lit(2)));sign=op('fp-calc',Z,lit(11),data(item),Z)
        result(inf,op('mul',lit(2),sign if reverse else op('not',sign)))
        fp.set(item,call('floatDecimal',item,lit(2)))
    result(b,call('numberOp',lit(6),left,right))

    b=c.helper('floatingOp',['opcode','left','right'])
    code,left,right=reg('opcode'),reg('left'),reg('right')
    result(b.branch(eq(code,lit(6))),call('floatOrder',left,right))
    tag=b.bind(lit(FLOAT))
    b.branch(either(eq(read(left),lit(DOUBLE)),eq(read(right),lit(DOUBLE)))).set(tag,lit(DOUBLE))
    a=b.bind(call('toFloating',tag,left));d=b.bind(call('toFloating',tag,right))
    quotient=b.branch(eq(code,lit(3)));ca=quotient.bind(classify(a));cd=quotient.bind(classify(d))
    require(quotient,op('ne',cd,ONE),'FOAR0001')
    require(quotient,both(op('lt',ca,lit(2)),op('ne',cd,lit(3))),'FOAR0002')
    result(quotient.branch(eq(cd,lit(2))),c.atomic_constant(INT,0))
    x=quotient.bind(call('floatDecimal',a,lit(2)));y=quotient.bind(call('floatDecimal',d,lit(2)))
    result(quotient,call('numberOp',code,x,y))
    p=b.bind(op('fp-calc',eq(tag,lit(FLOAT)),code,data(a),data(d)))
    result(b,b.record([tag,p]))


def general_operand(c):
    from .semantic import single
    from .ir import node
    b=c.helper('generalOperand',['state','item','other']);it,other=reg('item'),reg('other')
    result(b.branch(op('ne',read(it),lit(UNTYPED))),it)
    k=b.bind(read(other))
    result(b.branch(floating(k)),call('requireFloating',k,it))
    from .integers import numeric
    exact=b.branch(either(numeric(k),eq(k,lit(DEC))))
    parsed=exact.bind(call('parseDecimal',data(it)))
    result(exact.branch(parsed),parsed);result(exact,call('requireFloating',lit(DOUBLE),it))
    if c.binary_atoms:
        from .semantic import HEX,BASE64
        for kind,name in [(HEX,'parseHex'),(BASE64,'parseBase64')]:
            binary=b.branch(eq(k,lit(kind)))
            parsed=binary.bind(call(name,data(it)));require(binary,parsed,'FORG0001');result(binary,parsed)
    if c.calendars:
        from .calendar_values import calendar_kind, general_operand as calendar_operand
        target=b.branch(calendar_kind(k))
        result(target,calendar_operand(c,target,it,k))
    if c.durations:
        from .durations import duration_kind
        duration=b.branch(duration_kind(k))
        result(duration,single(duration,c.cast(node('cast',type='duration'),duration,duration.vector([it]))))
    boolean=b.branch(eq(k,lit(BOOL)))
    result(boolean,single(boolean,c.cast(node('cast',type='boolean',optional='0'),boolean,boolean.vector([it]))))
    result(b,it)
    b=c.helper('requireFloating',['kind','item'])
    v=b.bind(call('toFloating',reg('kind'),reg('item')));require(b,v,'FORG0001');result(b,v)
