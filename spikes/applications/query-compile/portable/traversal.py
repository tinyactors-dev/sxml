"""Generate loops for standard higher-order functions over sequences, maps and arrays."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ARRAY, BOOL, INT, MAP, add1, append, box, builder, data,
                       eq, finish, push, require, single, typed, value)

NAMES = {
    'array': {'build','filter','fold-left','fold-right','for-each','for-each-pair','index-where'},
    'map': {'filter','for-each'},
    'fn': {'filter','fold-left','fold-right','for-each','for-each-pair','index-where',
           'take-while','drop-while','every','some'},
}


def callback(c, b, target, args):
    """XPath 4.0 permits a callback to consume a prefix of the supplied arguments."""
    length = len(args)
    c.flexible_calls.add(length)
    return b.bind(call('callback'+str(length), c.state, reg('active'), target, *args))


def traverse(c, ns, name, args, b):
    source = args[0]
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
            rest.body.append(node('continue'))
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
