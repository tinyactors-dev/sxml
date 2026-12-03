"""Lower node accessors and document-order selections over the shared tree tape."""
from .ir import call, element, lit, node, op, read
from .semantic import (ATTR, BOOL, ELEM, JNODE, NAMESPACE, NODE, STR, add1, append,
                       both, builder, data, each, either, eq, field, finish, generic_node,
                       push, require, single, typed, value)

NAMES={'distinct-ordered-nodes','innermost','outermost','has-children','siblings','generate-id','nilled','lang'}


def nesting(c,b,name,seq):
    from .jnodes import register
    register(c)
    def check(bb,item,i):
        require(bb,generic_node(read(item)))
        # A standalone JTree root has no assigned subtree end yet.
        bb.branch(eq(read(item),lit(JNODE))).bind(call('jMaterialize',item))
    each(b,seq,check)
    ordered=c.operation(b,('document_order',),[seq],c.ordered)
    if name=='distinct-ordered-nodes':return ordered
    out=builder(b);last=b.bind(lit(0))
    def ancestor(a,n):
        x,y=data(a),data(n)
        return both(eq(field(x,7),field(y,7)),both(op('lt',field(x,1),field(y,1)),
                                                   op('lt',field(y,1),field(x,3))))
    def visit(bb,item,i):
        skip=bb.bind(lit(0))
        if name=='innermost':
            nxt=add1(i);yes=bb.branch(op('lt',nxt,read(ordered)))
            yes.set(skip,ancestor(item,element(ordered,nxt)))
        else:bb.branch(last).set(skip,ancestor(last,item))
        keep=bb.branch(op('not',skip));push(keep,out,item);keep.set(last,item)
    each(b,ordered,visit)
    return finish(b,out)


def has_children(c,b,item):
    d=data(item);answer=b.bind(lit(0))
    js=b.branch(eq(read(item),lit(JNODE)))
    seq=field(d,5)
    # A JNode wrapping a sequence has one child per item, except that a
    # singleton collection instead has one child per member or entry.
    js.set(answer,op('gt',read(seq),lit(1)))
    one=js.branch(eq(read(seq),lit(1)));single_item=element(seq,lit(0))
    from .semantic import ARRAY, MAP
    coll=one.branch(either(eq(read(single_item),lit(ARRAY)),eq(read(single_item),lit(MAP))))
    coll.set(answer,op('ne',read(data(single_item)),lit(0)))
    xml=js.child(node('else'))
    pos=xml.bind(add1(field(d,1)));tape=read(field(d,7))
    scan=xml.child(node('while',op('lt',pos,field(d,3))))
    kind=read(data(element(tape,pos)))
    child=scan.branch(op('not',either(eq(kind,lit(ATTR)),eq(kind,lit(NAMESPACE)))))
    child.set(answer,lit(1));child.body.append(node('break'));scan.set(pos,add1(pos))
    return answer


def language(c,b,args):
    out=b.bind(c.empty);yes=b.branch(read(args[1]))
    from .library import case_text
    c.unicode_collation=True
    wanted=yes.bind(case_text(c,yes,c.string_of(yes,args[0]),'lower-case'))
    item=yes.bind(single(yes,args[1]));typed(yes,item,NODE)
    found=yes.bind(lit(0));answer=yes.bind(lit(0))
    loop=yes.child(node('while',both(item,op('not',found))))
    d=data(item);elt=loop.branch(eq(read(d),lit(ELEM)))
    pos=elt.bind(add1(field(d,1)));tape=read(field(d,7))
    attrs=elt.child(node('while',op('lt',pos,field(d,3))))
    row=data(element(tape,pos));kind=read(row)
    attrs.branch(op('not',either(eq(kind,lit(ATTR)),eq(kind,lit(NAMESPACE))))).body.append(node('break'))
    match=both(call('string_eq',field(row,4),c.string('lang')),
               call('string_eq',field(row,5),c.string('http://www.w3.org/XML/1998/namespace')))
    lang=attrs.branch(both(eq(kind,lit(ATTR)),match));lang.set(found,lit(1))
    actual=lang.bind(case_text(c,lang,field(row,6),'lower-case'))
    prefix=lang.branch(call('slice_eq',actual,lit(0),wanted))
    prefix.set(answer,eq(read(wanted),read(actual)))
    longer=prefix.branch(op('lt',read(wanted),read(actual)))
    longer.set(answer,eq(element(actual,read(wanted)),lit(45)))
    lang.body.append(node('break'));attrs.set(pos,add1(pos))
    loop.set(item,field(d,2))
    yes.set(out,value(yes,BOOL,answer));return out


def builtin(c,b,name,args):
    if name=='lang' and len(args)==2:return language(c,b,args)
    if len(args)!=1:raise ValueError('unsupported fn:'+name+' arity')
    seq=args[0]
    if name in ('distinct-ordered-nodes','innermost','outermost'):return nesting(c,b,name,seq)
    out=b.bind(value(b,STR,c.empty_string) if name=='generate-id' else
               value(b,BOOL,lit(0)) if name=='has-children' else c.empty)
    yes=b.branch(read(seq));item=single(yes,seq);require(yes,generic_node(read(item)))
    d=data(item)
    if name=='generate-id':
        # Each node description occupies a unique stable address in this evaluation.
        text=builder(yes);push(yes,text,lit(ord('n')));append(yes,text,yes.bind(call('intText',d)))
        yes.set(out,value(yes,STR,finish(yes,text)))
    elif name=='has-children':yes.set(out,value(yes,BOOL,has_children(c,yes,item)))
    elif name=='siblings':
        yes.set(out,seq);p=field(d,2)
        child=yes.branch(both(p,op('not',either(eq(read(d),lit(ATTR)),eq(read(d),lit(NAMESPACE))))))
        child.set(out,c.step(node('step',axis='child',type='any'),child,p))
    elif name=='nilled':
        typed(yes,item,NODE)
        # The current node ABI and constructors carry untyped XML.
        elem=yes.branch(eq(read(d),lit(ELEM)));elem.set(out,value(elem,BOOL,lit(0)))
    return out


def document_test(c, b, item, inner):
    """document-node(E) admits one matching element, comments and PIs."""
    from .semantic import DOC, TEXT, result
    result(b.branch(op('ne', read(item), lit(NODE))), lit(0))
    document = b.bind(data(item))
    result(b.branch(op('ne', read(document), lit(DOC))), lit(0))
    items = b.bind(read(field(document, 7)))
    cursor = b.bind(add1(field(document, 1)))
    found = b.bind(lit(0))
    loop = b.child(node('while', op('lt', cursor, field(document, 3))))
    child = loop.bind(element(items, cursor))
    descriptor = loop.bind(data(child))
    kind = read(descriptor)
    result(loop.branch(eq(kind, lit(TEXT))), lit(0))
    elem = loop.branch(eq(kind, lit(ELEM)))
    result(elem.branch(found), lit(0))
    result(elem.branch(op('not', c.node_match(elem, child, inner))), lit(0))
    elem.set(found, lit(1))
    loop.set(cursor, field(descriptor, 3))
    return found
