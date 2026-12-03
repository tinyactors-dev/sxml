"""Generate JTree identity, key/value access and a lazy preorder tape for axes."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ARRAY, INT, JNODE, MAP, QNAME, add1, append, both, box, builder,
                       data, each, either, eq, field, finish, push, require, result, single,
                       string_kind, typed, value, vector_space)

ZERO=lit(0)
ONE=lit(1)


def register(c):
    if c.program.find("function[@name='jRoot']") is not None:return
    b=c.helper('jRoot',['values']);tree=b.record([ZERO,ZERO])
    d=b.record([lit(7),ZERO,ZERO,ZERO,c.empty,reg('values'),ZERO,tree])
    root=box(b,JNODE,d);b.write(tree,ONE,root);result(b,root)

    # A frame holds a node, its child sequence, the source kind, its next
    # position and the preceding frame. No evaluator or target recursion.
    b=c.helper('jFrame',['item','previous']);it=reg('item');seq=field(data(it),5)
    children=b.bind(seq);kind=b.bind(ZERO)
    some=b.branch(eq(read(seq),ONE));member=some.bind(element(seq,ZERO))
    some.set(kind,read(member));collection=some.branch(either(eq(kind,lit(ARRAY)),eq(kind,lit(MAP))))
    collection.set(children,data(member));collection.child(node('else')).set(children,c.empty)
    result(b,b.record([it,children,kind,ZERO,reg('previous')]))

    b=c.helper('jMaterialize',['item']);tree=field(data(reg('item')),7)
    result(b.branch(read(tree)),read(tree))
    root=b.bind(field(tree,1));nodes=builder(b);push(b,nodes,root)
    frame=b.bind(call('jFrame',root,ZERO))
    loop=b.child(node('while',frame));parent=loop.bind(read(frame));children=loop.bind(data(frame))
    i=loop.bind(field(frame,3));done=loop.branch(eq(i,read(children)))
    done.write(data(parent),lit(3),read(nodes));done.set(frame,field(frame,4))
    child=done.child(node('else'));raw=child.bind(element(children,i))
    key=child.bind(ZERO);seq=child.bind(raw);kind=child.bind(field(frame,2))
    entry=child.branch(eq(kind,lit(MAP)));entry.set(key,entry.vector([read(raw)]));entry.set(seq,data(raw))
    pos=entry.child(node('else'));pos.set(key,value(pos,INT,add1(i)))
    singleton=pos.branch(op('ne',kind,lit(ARRAY)));singleton.set(seq,singleton.vector([raw]))
    child.write(frame,lit(3),add1(i))
    d=child.record([lit(7),read(nodes),parent,ZERO,key,seq,ZERO,tree])
    item=box(child,JNODE,d);push(child,nodes,item);child.set(frame,call('jFrame',item,frame))
    table=finish(b,nodes);b.write(tree,ZERO,table);result(b,table)


def builtin(c,b,ns,name,args):
    s=args[0]
    if ns=='fn' and name=='jtree':
        register(c);return b.vector([b.bind(call('jRoot',s))])
    if ns=='fn' and name in ('jkey','jvalue'):
        out=b.bind(s);some=b.branch(read(s));it=single(some,s)
        if name=='jkey':
            d=typed(some,it,JNODE);some.set(out,field(d,4))
        else:
            yes=some.branch(eq(read(it),lit(JNODE)));yes.set(out,field(data(it),5))
        return out
    if name=='of-members':
        members=vector_space(b,read(s))
        each(b,s,lambda bb,it,i:bb.write(members,add1(i),field(typed(bb,it,JNODE),5)))
        return value(b,ARRAY,members)
    register(c);typed(b,single(b,s),ARRAY)
    root=b.bind(call('jRoot',s))
    return c.step(node('step',axis='child',type='jnode'),b,root)


def type_matches(c,b,it,n):
    typ=n.get('type')
    valid=b.bind(eq(read(it),lit(JNODE)))
    if typ=='jnode':return valid
    spec=c.unit.find(f"jnode-test[@id='{typ}']")
    if spec is None:raise ValueError('missing checked JNode test '+typ)
    yes=b.branch(valid);key=field(data(it),4)
    if spec.get('key')=='root':
        yes.set(valid,op('not',read(key)))
    elif spec.get('key')=='constant':
        k=spec.find('key').get('type');lex=spec.find('key').get('lexical')
        if k=='string':constant=c.string_key(lex)
        elif k=='integer':constant=c.integer_literal(int(lex))
        else:
            if k=='decimal':atom=node('decimal',value=lex)
            elif k=='boolean':atom=node('boolean',value=int(lex in ('true','1')))
            elif k=='double':
                import struct
                lo,hi=struct.unpack('<II',struct.pack('<d',float(lex)))
                atom=node('double',lo=lo,hi=hi)
            elif k=='qname' and lex.startswith('Q{'):
                uri,local=lex[2:].split('}',1);atom=node('qname',uri=uri,name=local)
            else:raise ValueError('unsupported JNode key constraint '+k)
            constant=element(c.const_seq(node('constant',atom)),ZERO)
        yes.set(valid,both(read(key),call('sameMapKey',element(key,ZERO),constant,ZERO)))
    constraint=spec.find('value')
    if constraint is not None:
        check=yes.branch(valid)
        match=c.type_test(node('instance_of',**constraint.attrib),check,field(data(it),5))
        check.set(valid,data(element(match,ZERO)))
    return valid


def step_match(c,b,it,n):
    typ=n.get('type')
    if typ=='jnode' or typ.startswith('jnode-test-'):return type_matches(c,b,it,n)
    if n.get('xnode')=='1' or typ not in ('any','element'):return ZERO
    if typ=='any' or ('name' not in n.attrib and 'uri' not in n.attrib):return ONE
    key=field(data(it),4);out=b.bind(ZERO);some=b.branch(read(key));item=some.bind(element(key,ZERO))
    if n.get('qualified')!='1' and 'name' in n.attrib and 'uri' in n.attrib:
        some.set(out,both(string_kind(read(item)),call('string_eq',data(item),c.string(n.get('name')))))
    else:
        q=some.branch(eq(read(item),lit(QNAME)));match=ONE
        for offset,attr in ((0,'name'),(1,'uri')):
            if attr in n.attrib:match=both(match,call('string_eq',field(data(item),offset),c.string(n.get(attr))))
        q.set(out,match)
    return out


def navigational(n,focus,bindings=None):
    """Classify the result positions of a checked path body (XPath 4.0 §4.7.3)."""
    bindings={} if bindings is None else bindings
    if n.tag in ('step','document_order'):return True
    if n.tag=='map':return bool(int(n.get('flags')) & 6)
    if n.tag=='static_call':return n.get('namespace')=='fn' and n.get('builtin')=='root'
    if n.tag=='let':return navigational(n[1],focus,{**bindings,n.get('slot'):n[0]})
    if n.tag=='conditional':return all(navigational(x,focus,bindings) for x in n[1:])
    if n.tag in ('atom','treat','filter'):return navigational(n[0],focus,bindings)
    if n.tag=='sequence' or n.tag=='binary' and n.get('op') in ('union','intersect','except'):
        return all(navigational(x,focus,bindings) for x in n)
    if n.tag=='slot':
        slot=n.get('id')
        return slot==focus or slot in bindings and navigational(bindings[slot],focus,bindings)
    return False


def select(c,b,item,keys):
    if c.program.find("function[@name='jSelect']") is None:
        fn=c.helper('jSelect',['item','selector'])
        children=c.step(node('step',axis='child',type='jnode'),fn,reg('item'))
        raw=fn.bind(call('atomizeSeq',reg('selector')));out=builder(fn)
        def child(bb,it,i):
            key=element(field(data(it),4),ZERO)
            def match(cc,probe,j):
                hit=cc.branch(call('sameMapKey',key,probe,ZERO))
                push(hit,out,it);hit.body.append(node('break'))
            each(bb,raw,match)
        each(fn,children,child);result(fn,finish(fn,out))
    return b.bind(call('jSelect',item,keys))


def unwrap(c,b,seq,typ):
    """Coercion expands an unmatched JNode to its jvalue before cardinality checks."""
    name='jUnwrap'+str(len(c.jcoercions))
    if typ not in c.jcoercions:
        c.jcoercions[typ]=name
        fn=c.helper(name,['state','s']);s=reg('s');needed=fn.bind(ZERO)
        def needs(bb,it):
            test=eq(read(it),lit(JNODE))
            if typ.startswith(('choice-','jnode-test-')):
                return both(test,op('not',c.matches_type(bb,it,node('type',type=typ))))
            return test
        def probe(bb,it,i):
            hit=bb.branch(needs(bb,it));hit.set(needed,ONE);hit.body.append(node('break'))
        each(fn,s,probe);result(fn.branch(op('not',needed)),s)
        buf=builder(fn)
        def expand(bb,it,i):
            jn=bb.branch(needs(bb,it));append(jn,buf,jn.bind(call(name,c.state,field(data(it),5))))
            push(jn.child(node('else')),buf,it)
        each(fn,s,expand);result(fn,finish(fn,buf))
    return b.bind(call(c.jcoercions[typ],c.state,seq))
