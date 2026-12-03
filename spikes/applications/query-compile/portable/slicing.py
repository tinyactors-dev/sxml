"""One positional slice kernel for XDM sequences and array member vectors."""
from .ir import call, lit, node, op, read
from .semantic import ARRAY, INT, NEG, add1, box, builder, data, eq, finish, push, single, typed, value
from .integers import numeric
from .semantic import require


def slice_items(c, b, array, args):
    items=typed(b,single(b,args[0]),ARRAY) if array else args[0]
    zero,one=c.integer_literal(0),c.integer_literal(1)
    count=box(b,INT,read(items))
    def arithmetic(bb,opcode,x,y):
        return bb.bind(call('integerOp',lit(opcode),x,y))
    def order(x,y):
        return call('integerOrder',x,y)
    def is_zero(x):
        return op('and',eq(read(x),lit(INT)),op('not',data(x)))
    def bound(i):
        result=b.bind(zero)
        if i<len(args):
            present=b.branch(read(args[i]))
            supplied=single(present,args[i]);require(present,numeric(read(supplied)))
            present.set(result,supplied)
        return result

    start,end,step=(bound(i) for i in (1,2,3))
    def normalize(bb,x,default):
        unset=bb.branch(is_zero(x));unset.set(x,default)
        negative=unset.child(node('else')).branch(eq(read(x),lit(NEG)))
        negative.set(x,arithmetic(negative,0,arithmetic(negative,0,count,x),one))

    first=b.bind(one);last=b.bind(count)
    descending=b.branch(eq(read(step),lit(NEG)));descending.set(first,count);descending.set(last,one)
    normalize(b,start,first);normalize(b,end,last)
    implicit=b.branch(is_zero(step));implicit.set(step,one)
    implicit.branch(eq(order(end,start),lit(0))).set(step,c.integer_literal(-1))
    reverse=b.bind(eq(read(step),lit(NEG)))
    back=b.branch(reverse)
    for position,default in ((start,one),(end,count)):
        back.set(position,arithmetic(back,1,zero,position))
        normalize(back,position,default)
    back.set(step,arithmetic(back,1,zero,step))
    # Advance directly to the first in-range position congruent to start.
    early=b.branch(eq(order(start,one),lit(0)))
    remainder=arithmetic(early,4,arithmetic(early,1,one,start),step)
    early.set(start,one)
    gap=early.branch(op('not',is_zero(remainder)))
    gap.set(start,arithmetic(gap,0,one,arithmetic(gap,1,step,remainder)))
    b.branch(eq(order(end,count),lit(2))).set(end,count)
    output=builder(b)
    valid=b.branch(op('le',order(start,end),lit(1)))
    # These positions have been clipped to the actual vector length.
    pos=valid.bind(data(start));stop=valid.bind(data(end))
    loop=valid.child(node('while',lit(1)))
    source=loop.bind(pos)
    loop.branch(reverse).set(source,add1(op('sub',read(items),pos)))
    push(loop,output,read(items,source))
    loop.branch(op('ne',read(step),lit(INT))).body.append(node('break'))
    loop.branch(op('gt',data(step),op('sub',stop,pos))).body.append(node('break'))
    loop.set(pos,op('add',pos,data(step)))
    sequence=finish(b,output)
    return value(b,ARRAY,sequence) if array else sequence
