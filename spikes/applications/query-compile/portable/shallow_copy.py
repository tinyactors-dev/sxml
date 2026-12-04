"""Generate XSLT shallow copies using the checked XNode and JNode representations."""
from .frontend import need
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ARRAY, DOC, ELEM, JNODE, MAP, NODE, box, builder, collection_box, data, each,
                       either, eq, field, finish, push, require, result)

ZERO, ONE = lit(0), lit(1)


def register(c,preserve,inherit,keep_types):
    symbol="shallowCopy" if preserve else "shallowCopyWithoutNamespaces"
    if not inherit:symbol+="WithoutInheritance"
    if keep_types:symbol+="PreservingTypes"
    if c.program.find(f"function[@name='{symbol}']") is not None:
        return symbol
    from .jnodes import register as jnodes
    from .map_index import register as map_index
    jnodes(c)
    map_index(c)

    item=reg('item')
    if c.program.find("function[@name='copyContainerKind']") is None:
        b=c.helper('copyContainerKind',['item'])
        # A JNode with multiple values is a leaf for xsl:copy.
        seq=field(data(item),5)
        result(b.branch(op('ne',read(seq),ONE)),ZERO)
        kind=b.bind(read(element(seq,ZERO)))
        result(b.branch(either(eq(kind,lit(ARRAY)),eq(kind,lit(MAP)))),kind)
        result(b,ZERO)

    b=c.helper(symbol,['state','item','content','container','base'])
    content,container=reg('content'),reg('container')
    j=b.branch(eq(read(item),lit(JNODE)))
    new_value=j.bind(field(data(item),5))
    build=j.branch(container)
    members=builder(build)
    index=build.record([ZERO,ZERO,ZERO])

    def add(bb,member,_):
        part=bb.bind(bb.vector([member]))
        bb.branch(eq(read(member),lit(JNODE))).set(part,field(data(member),5))
        arr=bb.branch(eq(container,lit(ARRAY)))
        push(arr,members,part)
        obj=arr.child(node('else'))
        require(obj,eq(read(part),ONE),'XTTE3375')
        pairmap=obj.bind(element(part,ZERO))
        require(obj,eq(read(pairmap),lit(MAP)),'XTTE3375')

        def put(cc,pair,_):
            slot=cc.bind(call('mapAssemblySlot',index,members,read(pair)))
            entry=cc.bind(read(slot))
            existing=cc.branch(entry)
            existing.write(entry,ZERO,read(pair))
            existing.write(entry,ONE,data(pair))
            fresh=existing.child(node('else'))
            stored=fresh.record([read(pair),data(pair)])
            push(fresh,members,stored)
            fresh.write(slot,ZERO,stored)
        each(obj,data(pairmap),put)

    each(build,content,add)
    build.set(new_value,build.vector([collection_box(build,container,finish(build,members),eq(container,lit(MAP)))]))
    copied=j.bind(call('jRoot',new_value))
    j.write(data(copied),lit(4),field(data(item),4))
    result(j,j.vector([copied]))

    x=b.branch(eq(read(item),lit(NODE)))
    desc=data(item)
    for kind in (DOC,ELEM):
        root=x.branch(eq(read(desc),lit(kind)))
        result(root,c.assemble(root,kind,True,field(desc,4),field(desc,5),
                              c.empty_string,content,field(desc,8),item if kind==ELEM and preserve else None,preserve=preserve,inherit=inherit,base=reg('base'),property_source=desc,keep_types=keep_types))
    tree=c.new_tree(x)
    copied=box(x,NODE,c.node_description(x,[read(desc),ZERO,ZERO,ONE,field(desc,4),field(desc,5),
                                 field(desc,6),tree,field(desc,8)],source=desc))
    nodes=x.vector([copied])
    x.write(tree,ZERO,nodes)
    result(x,nodes)
    result(b,b.vector([item]))
    return symbol


def lower(c,n,env,b):
    # Only the namespace-copy flags and the untyped copy modes are implemented.
    flags=int(n.get('flags'))
    need((flags & ~3) in (8,12) and n.get('namespaces')=='0','unsupported xsl:copy namespace or validation flags')
    symbol=register(c,(flags & 1)==0,(flags & 2)==0,bool(flags&4))
    seq=c.atom(n[1],env,b)
    require(b,op('le',read(seq),ONE),'XTTE3180')
    out=b.bind(c.empty)
    yes=b.branch(read(seq))
    item=yes.bind(element(seq,ZERO))
    container=yes.bind(ZERO)
    j=yes.branch(eq(read(item),lit(JNODE)))
    j.set(container,call('copyContainerKind',item))
    content=c.empty
    if len(n)>2:
        needed=yes.bind(container)
        x=yes.branch(eq(read(item),lit(NODE)))
        kind=read(data(item))
        x.set(needed,either(eq(kind,lit(ELEM)),eq(kind,lit(DOC))))
        content=yes.bind(c.empty)
        evaluate=yes.branch(needed)
        evaluate.set(content,c.expr(n[2],env,evaluate))
    base=c.string(c.static_base(n)) if c.observes_base else c.empty_string
    yes.set(out,call(symbol,c.state,item,content,container,base))
    return out
