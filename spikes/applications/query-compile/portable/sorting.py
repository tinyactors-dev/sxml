"""Stable merge sort shared by stylesheet, sequence and array lowering."""
from .ir import call, element, lit, node, op, read
from .semantic import (ARRAY, DOUBLE, INT, MAP, STR, UNTYPED, add1, both, builder, data, each, eq, field, finish, push,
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


def key_order(c,b,left,right,mode):
    def compare(block,x,y,collation):
        order=block.bind(ONE)
        def part(inner,item,i):
            inner.branch(op('ge',i,read(y))).body.append(node('break'))
            inner.set(order,call('compareAtomic',item,element(y,i),collation))
            inner.branch(op('ne',order,ONE)).body.append(node('break'))
        each(block,x,part)
        tie=block.branch(eq(order,ONE))
        tie.set(order,op('add',op('ge',read(x),read(y)),op('gt',read(x),read(y))))
        return order
    return c.operation(b,('key-order',),[left,right,mode],compare)


def extreme(c,b,name,args,default):
    items=args[0]
    mode=c.collation(b,args[1] if len(args)>1 else None,default)
    target=b.bind(ZERO)
    if len(args)>2:
        given=b.branch(read(args[2]));given.set(target,single(given,args[2]))
        require(given,op('le',call('functionArity',target),ONE))
    keys=vector_space(b,read(items))
    def decorate(bb,it,i):
        part=bb.vector([it]);key=bb.bind(part)
        if len(args)>2:
            given=bb.branch(target);given.set(key,callback(c,given,target,[part]))
        atoms=bb.bind(call('atomizeSeq',key));converted=bb.bind(atoms)
        def cast(inner,atom,j):
            untyped=inner.branch(eq(read(atom),lit(UNTYPED)))
            copy=untyped.branch(eq(converted,atoms));copy.set(converted,call('slice',atoms,ZERO,read(atoms)))
            number=untyped.bind(call('toFloating',lit(DOUBLE),atom))
            require(untyped,number,'FORG0001');untyped.write(converted,add1(j),number)
        each(bb,atoms,cast);bb.write(keys,add1(i),converted)
    each(b,items,decorate)
    best=b.bind(c.empty)
    def select(bb,key,i):
        first=bb.branch(op('not',i));first.set(best,key)
        rest=first.child(node('else'))
        rest.branch(eq(key_order(c,rest,key,best,mode),lit(2 if name=='highest' else 0))).set(best,key)
    each(b,keys,select)
    out=builder(b)
    def retain(bb,it,i):
        hit=bb.branch(eq(key_order(c,bb,element(keys,i),best,mode),ONE))
        push(hit,out,it)
    each(b,items,retain)
    return finish(b,out)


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
                inner.set(order,key_order(c,inner,left,right,data(d)))
                inner.branch(field(d,2)).set(order,op('sub',lit(2),order))
                inner.branch(op('ne',order,ONE)).body.append(node('break'))
            each(bb,defs,by_key)
            return op('le',order,ONE)

    merge_rows(b,rows,scratch,count,before)
    if name!='sort-with':
        each(b,rows,lambda bb,row,i:bb.write(rows,add1(i),read(row)))
    return value(b,ARRAY,rows) if array else rows
