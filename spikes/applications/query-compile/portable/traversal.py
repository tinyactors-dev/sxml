"""Generate loops for standard higher-order functions over sequences, maps and arrays."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ARRAY, BOOL, INT, MAP, add1, append, box, builder, data, each,
                       eq, finish, push, require, single, typed, value)

NAMES = {
    'array': {'build','filter','fold-left','fold-right','for-each','for-each-pair','index-where'},
    'map': {'filter','for-each'},
    'fn': {'do-until','while-do','partition','scan','filter','fold-left','fold-right','for-each','for-each-pair','index-where',
           'take-while','drop-while','every','some'},
}


def callback(c, b, target, args):
    """XPath 4.0 permits a callback to consume a prefix of the supplied arguments."""
    length = len(args)
    c.flexible_calls.add(length)
    return b.bind(call('callback'+str(length), c.state, reg('active'), target, *args))


def traverse(c, ns, name, args, b):
    source = args[0]
    if name in ('do-until','while-do'):
        until=name=='do-until'
        action=single(b,args[1 if until else 2]);predicate=single(b,args[2 if until else 1])
        for function in (action,predicate):require(b,op('le',call('functionArity',function),lit(2)))
        accumulator=b.bind(source);index=b.bind(lit(1))
        loop=b.child(node('while',lit(1)));position=value(loop,INT,index)
        if until:loop.set(accumulator,callback(c,loop,action,[accumulator,position]))
        test=c.truth(loop,callback(c,loop,predicate,[accumulator,position]))
        loop.branch(test if until else op('not',test)).body.append(node('break'))
        if not until:loop.set(accumulator,callback(c,loop,action,[accumulator,position]))
        loop.set(index,add1(index))
        return accumulator
    if name=='partition':
        action=single(b,args[1])
        require(b,op('le',call('functionArity',action),lit(3)))
        out=builder(b);start=b.bind(lit(0))
        def close(bb,end):
            count=op('sub',end,start)
            members=bb.bind(op('alloc',add1(count)))
            bb.write(members,lit(0),count)
            def member(cc,j):
                cc.write(members,add1(j),cc.vector([element(source,op('add',start,j))]))
            bb.loop(count,member)
            push(bb,out,box(bb,ARRAY,members))
            bb.set(start,end)
        def consider(bb,item,i):
            rest=bb.branch(i)
            prior=rest.bind(call('slice',source,start,op('sub',i,start)))
            split=callback(c,rest,action,[prior,rest.vector([item]),value(rest,INT,add1(i))])
            close(rest.branch(c.truth(rest,split)),i)
        each(b,source,consider)
        close(b.branch(read(source)),read(source))
        return finish(b,out)
    if name=='scan':
        accumulator=b.bind(args[1]);action=single(b,args[2])
        require(b,op('le',call('functionArity',action),lit(3)))
        out=builder(b)
        push(b,out,box(b,ARRAY,b.vector([accumulator])))
        def step(bb,item,i):
            updated=callback(c,bb,action,[accumulator,bb.vector([item]),value(bb,INT,add1(i))])
            bb.set(accumulator,updated)
            push(bb,out,box(bb,ARRAY,bb.vector([accumulator])))
        each(b,source,step)
        return finish(b,out)
    building = ns=='array' and name=='build'
    sequence = ns=='fn' or building
    items = source if sequence else typed(b,single(b,source),ARRAY if ns=='array' else MAP)
    pair = name=='for-each-pair'
    fold = name in ('fold-left','fold-right')
    optional = building or name in ('every','some')
    target = b.bind(lit(0))
    if len(args)>1:
        supplied = b.branch(read(args[-1])) if optional else b
        supplied.set(target,single(supplied,args[-1]))
        available = 2 if fold else 3 if pair or ns=='map' else 2
        require(supplied,op('le',call('functionArity',target),lit(available)))
    count = b.bind(read(items))
    if pair:
        other = args[1] if sequence else typed(b,single(b,args[1]),ARRAY)
        b.branch(op('lt',read(other),count)).set(count,read(other))
    out = b.bind(args[1]) if fold else builder(b)
    if name in ('every','some','drop-while'):
        flag = b.bind(lit(int(name=='every')))

    def visit(bb,i):
        index = op('sub',op('sub',count,lit(1)),i) if name=='fold-right' else i
        entry = bb.bind(element(items,index))
        member = bb.vector([entry]) if sequence else entry
        position = value(bb,INT,add1(i))
        if ns=='map':
            inputs = [bb.vector([read(entry)]), data(entry), position]
        elif fold:
            inputs = [out,member] if name=='fold-left' else [member,out]
        elif pair:
            second = bb.bind(element(other,index))
            inputs = [member,bb.vector([second]) if sequence else second,position]
        else:
            inputs = [member,position]
        if name=='drop-while':
            rest=bb.branch(flag)
            push(rest,out,entry)
            bb=rest.child(node('else'))
        if optional:
            v = bb.bind(member)
            if len(args)>1:
                yes=bb.branch(target)
                yes.set(v,callback(c,yes,target,inputs))
        else:
            v = callback(c,bb,target,inputs)
        if fold:bb.set(out,v)
        elif name in ('filter','index-where'):
            hit=bb.branch(c.truth(bb,v))
            push(hit,out,box(hit,INT,add1(i)) if name=='index-where' else entry)
        elif name in ('every','some'):
            decisive=bb.branch(eq(c.truth(bb,v),lit(int(name=='some'))))
            decisive.set(flag,lit(int(name=='some')))
            decisive.body.append(node('break'))
        elif name=='take-while':
            bb.branch(op('not',c.truth(bb,v))).body.append(node('break'))
            push(bb,out,entry)
        elif name=='drop-while':
            hit=bb.branch(op('not',c.truth(bb,v)));hit.set(flag,lit(1));push(hit,out,entry)
        elif ns=='array':push(bb,out,v)
        else:append(bb,out,v)

    b.loop(count,visit)
    if fold:return out
    if name in ('every','some'):return value(b,BOOL,flag)
    values=finish(b,out)
    if ns=='array' and name!='index-where':return value(b,ARRAY,values)
    if ns=='map' and name=='filter':return value(b,MAP,values)
    return values
