"""Generate default deep equality over the checked XDM value and node layouts."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ARRAY, ATTR, BOOL, CLOSURE, DOC, ELEM, INT, MAP, NAMESPACE,
                       NODE, STR, TEXT, add1, append, both, box, builder, data, each,
                       either, eq, field, finish, push, result, single, typed, value)

ZERO,ONE=lit(0),lit(1)


def register(c):
    if getattr(c,'uses_deep_equal',False):return
    c.uses_deep_equal=True
    mode=reg('mode')
    b=c.helper('equalSeq',['a','b','mode']);x,y=reg('a'),reg('b')
    result(b.branch(op('ne',read(x),read(y))),ZERO)
    def pair(bb,it,i):
        ok=call('equalItem',it,element(y,i),mode)
        result(bb.branch(op('not',ok)),ZERO)
    each(b,x,pair);result(b,ONE)

    b=c.helper('equalItem',['a','b','mode'])
    result(b.branch(eq(x,y)),ONE)
    left,right=read(x),read(y)
    for kind in (MAP,ARRAY):
        match=b.branch(eq(left,lit(kind)))
        result(match.branch(op('ne',right,lit(kind))),ZERO)
        a,d=data(x),data(y)
        result(match.branch(op('ne',read(a),read(d))),ZERO)
        def entry(bb,member,i):
            if kind==MAP:
                slot=bb.bind(call('mapSlot',d,read(member)))
                result(bb.branch(op('not',slot)),ZERO)
                ok=call('equalSeq',data(member),data(read(d,slot)),mode)
            else:ok=call('equalSeq',member,element(d,i),mode)
            result(bb.branch(op('not',ok)),ZERO)
        each(match,a,entry);result(match,ONE)
    from .semantic import JNODE
    jn=b.branch(eq(left,lit(JNODE)))
    result(jn.branch(op('ne',right,lit(JNODE))),ZERO)
    result(jn,call('equalSeq',field(data(x),5),field(data(y),5),mode))
    nd=b.branch(eq(left,lit(NODE)))
    result(nd.branch(op('ne',right,lit(NODE))),ZERO)
    result(nd,call('equalNode',x,y,mode))
    closure=b.branch(eq(left,lit(CLOSURE)))
    result(closure.branch(op('ne',right,lit(CLOSURE))),ZERO)
    result(closure,call('equalClosure',data(x),data(y),mode))
    result(b,call('sameAtomic',x,y,mode))

    # Represent a significant run of text as one string; element children
    # retain their handles. A comment or PI does not interrupt a text run.
    b=c.helper('significantChildren',['item']);item=reg('item')
    children=c.step(node('step',axis='child',type='node'),b,item)
    out=builder(b);text=b.bind(ZERO)
    def flush(bb):
        if_text=bb.branch(text)
        push(if_text,out,box(if_text,STR,finish(if_text,text)));if_text.set(text,ZERO)
    def child(bb,it,i):
        kind=read(data(it))
        chars=bb.branch(eq(kind,lit(TEXT)))
        fresh=chars.branch(op('not',text));fresh.set(text,builder(fresh))
        append(chars,text,field(data(it),6))
        elem=bb.branch(eq(kind,lit(ELEM)));flush(elem);push(elem,out,it)
    each(b,children,child);flush(b);result(b,finish(b,out))
    b=c.helper('equalNode',['a','b','mode']);a,d=data(x),data(y)
    result(b.branch(op('ne',read(a),read(d))),ZERO)
    for offset in (4,5):
        result(b.branch(op('not',call('string_eq',field(a,offset),field(d,offset)))),ZERO)
    parent=b.branch(either(eq(read(a),lit(DOC)),eq(read(a),lit(ELEM))))
    elem=parent.branch(eq(read(a),lit(ELEM)))
    attrs=[c.step(node('step',axis='attribute',type='attribute'),elem,it) for it in (x,y)]
    result(elem.branch(op('ne',read(attrs[0]),read(attrs[1]))),ZERO)
    def attr(bb,it,i):
        found=bb.bind(ZERO)
        def candidate(inner,other,j):
            hit=inner.branch(call('equalNode',it,other,mode));hit.set(found,ONE);hit.body.append(node('break'))
        each(bb,attrs[1],candidate)
        result(bb.branch(op('not',found)),ZERO)
    each(elem,attrs[0],attr)
    # Force left and right collection in source order before comparison.
    a_children=parent.bind(call('significantChildren',x));b_children=parent.bind(call('significantChildren',y))
    result(parent,call('equalSeq',a_children,b_children,mode))
    result(b.branch(eq(read(a),lit(NAMESPACE))),call('string_eq',field(a,6),field(d,6)))
    result(b,call('sameAtomic',box(b,STR,field(a,6)),box(b,STR,field(d,6)),mode))


def closure_helper(c):
    b=c.helper('equalClosure',['a','b','mode']);a,d=reg('a'),reg('b')
    groups={row.get('function'):int(row.get('group')) for row in c.unit.findall('static-form')}
    def group(target):
        index=b.bind(read(target))
        for id in sorted(c.closures):
            if groups.get(id,int(id))!=int(id):
                b.branch(eq(read(target),lit(int(id)))).set(index,lit(groups[id]))
        return index
    left=group(a);right=group(d)
    result(b.branch(op('ne',left,right)),ZERO)
    for target,_ in c.adapters.values():
        converted=b.branch(eq(left,lit(target)))
        result(converted,call('equalItem',data(a),data(d),reg('mode')))
    for id in sorted(c.closures):
        captures=len(c.fns[id][0])
        if not captures:continue
        matched=b.branch(eq(read(a),lit(int(id))))
        def check(bb,i):
            ok=call('equalSeq',read(a,add1(i)),read(d,add1(i)),reg('mode'))
            result(bb.branch(op('not',ok)),ZERO)
        matched.loop(lit(captures),check)
    result(b,ONE)


def compare(c,ns,args,b,default):
    register(c)
    mode=c.collation(b,args[2] if len(args)==3 else None,default)
    if ns=='fn':return value(b,BOOL,call('equalSeq',args[0],args[1],mode))
    array=typed(b,single(b,args[0]),ARRAY);out=builder(b)
    def inspect(bb,member,i):
        hit=bb.branch(call('equalSeq',member,args[1],mode))
        push(hit,out,box(hit,INT,add1(i)))
    each(b,array,inspect)
    return finish(b,out)
