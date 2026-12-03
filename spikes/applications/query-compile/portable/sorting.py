"""Stable merge sort shared by stylesheet, sequence and array lowering."""
from .ir import call, element, lit, node, op, read
from .semantic import (ARRAY, INT, MAP, STR, add1, both, data, each, eq, field,
                       require, single, typed, value, vector_space)
from .traversal import callback

ZERO=lit(0)
ONE=lit(1)


def merge_rows(b,rows,scratch,count,before):
    width=b.bind(lit(1));rounds=b.child(node('while',op('lt',width,count)))
    start=rounds.bind(lit(0));runs=rounds.child(node('while',op('lt',start,count)))
    mid=runs.bind(op('add',start,width));runs.branch(op('gt',mid,count)).set(mid,count)
    end=runs.bind(op('add',mid,width));runs.branch(op('gt',end,count)).set(end,count)
    left=runs.bind(start);right=runs.bind(mid);dst=runs.bind(start)
    merge=runs.child(node('while',op('lt',dst,end)))
    take=merge.bind(eq(right,end));bothleft=merge.branch(both(op('lt',left,mid),op('lt',right,end)))
    bothleft.set(take,before(bothleft,element(rows,left),element(rows,right)))
    yes=merge.branch(take);yes.write(scratch,add1(dst),element(rows,left));yes.set(left,add1(left))
    no=yes.child(node('else'));no.write(scratch,add1(dst),element(rows,right));no.set(right,add1(right))
    merge.set(dst,add1(dst));runs.set(start,end)
    tmp=rounds.bind(rows);rounds.set(rows,scratch);rounds.set(scratch,tmp);rounds.set(width,op('mul',width,lit(2)))


def sort(c,b,array,name,args,default):
    items=typed(b,single(b,args[0]),ARRAY) if array else args[0]
    count=b.bind(read(items));rows=vector_space(b,count);scratch=vector_space(b,count)
    def member(bb,item):
        return item if array else bb.vector([item])
    def definition(bb,key,collation,order):
        target=bb.bind(ZERO)
        given=bb.branch(read(key))
        given.set(target,single(given,key))
        require(given,op('le',call('functionArity',target),ONE))
        descending=bb.bind(ZERO)
        if order is not None:
            present=bb.branch(read(order));text=typed(present,single(present,order),STR)
            present.set(descending,call('string_eq',text,c.string('descending')))
            require(present,op('add',descending,call('string_eq',text,c.string('ascending'))))
        return bb.record([target,c.collation(bb,collation,default),descending])

    if name=='sort-with':
        comparators=args[1]
        require(b,read(comparators))
        each(b,items,lambda bb,it,i:bb.write(rows,add1(i),it))
        def before(bb,x,y):
            comparison=bb.bind(ONE)
            def compare(inner,fn,j):
                answer=callback(c,inner,fn,[member(inner,x),member(inner,y)])
                number=single(inner,answer)
                inner.set(comparison,call('integerOrder',number,c.integer_literal(0)))
                inner.branch(op('ne',comparison,ONE)).body.append(node('break'))
            each(bb,comparators,compare)
            return op('le',comparison,ONE)
    else:
        if name=='sort':
            defs=b.vector([definition(b,args[2] if len(args)>2 else c.empty,
                                      args[1] if len(args)>1 else None,None)])
        else:
            defs=b.bind(c.empty)
            supplied=b.branch(read(args[1]));supplied.set(defs,vector_space(supplied,read(args[1])))
            def record(bb,it,i):
                typed(bb,it,MAP)
                def option(key):return bb.bind(call('lookupOne',it,c.string_key(key),lit(0)))
                d=definition(bb,option('key'),option('collation'),option('order'))
                bb.write(defs,add1(i),d)
            each(supplied,args[1],record)
            absent=supplied.child(node('else'));absent.set(defs,absent.vector([definition(absent,c.empty,None,None)]))

        def decorate(bb,item,i):
            keys=vector_space(bb,read(defs));part=member(bb,item)
            def compute(inner,d,j):
                key=inner.bind(part)
                if name=='sort-by' or len(args)>2:
                    provided=inner.branch(read(d));provided.set(key,callback(c,provided,read(d),[part]))
                inner.write(keys,add1(j),inner.bind(call('atomizeSeq',key)))
            each(bb,defs,compute)
            bb.write(rows,add1(i),bb.record([item,keys]))
        each(b,items,decorate)
        def before(bb,x,y):
            order=bb.bind(ONE)
            def by_key(inner,d,j):
                left=inner.bind(element(data(x),j));right=inner.bind(element(data(y),j))
                def compare(block,item,i):
                    block.branch(op('ge',i,read(right))).body.append(node('break'))
                    block.set(order,call('compareAtomic',item,element(right,i),data(d)))
                    block.branch(op('ne',order,ONE)).body.append(node('break'))
                each(inner,left,compare)
                tie=inner.branch(eq(order,ONE))
                tie.set(order,op('add',op('ge',read(left),read(right)),op('gt',read(left),read(right))))
                inner.branch(field(d,2)).set(order,op('sub',lit(2),order))
                inner.branch(op('ne',order,ONE)).body.append(node('break'))
            each(bb,defs,by_key)
            return op('le',order,ONE)

    merge_rows(b,rows,scratch,count,before)
    if name!='sort-with':
        each(b,rows,lambda bb,row,i:bb.write(rows,add1(i),read(row)))
    return value(b,ARRAY,rows) if array else rows
