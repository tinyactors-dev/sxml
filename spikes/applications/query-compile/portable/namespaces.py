"""Generate namespace rows retained by observable element construction."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ATTR, ELEM, MAP, NODE, NAMESPACE, QNAME, STR, URI, add1, append, both, box,
                       builder, data, each, either, eq, field, finish, push, require, result, single, typed, value)
from .string_types import TYPES


def register(c):
    if c.program.find("function[@name='declareNamespace']") is not None:return
    b=c.helper('declareNamespace',['nodes','owner','tree','prefix','uri'])
    nodes,owner,tree,prefix,uri=map(reg,['nodes','owner','tree','prefix','uri'])
    result(b.branch(op('not',read(uri))),lit(0))
    link=b.bind(field(data(owner),9))
    loop=b.child(node('while',link))
    old=loop.bind(data(read(link)))
    result(loop.branch(call('string_eq',field(old,4),prefix)),lit(0))
    loop.set(link,data(link))
    rank=b.bind(read(nodes))
    desc=c.node_description(b,[lit(NAMESPACE),rank,owner,add1(rank),prefix,c.empty_string,uri,tree,c.empty_string])
    item=box(b,NODE,desc)
    push(b,nodes,item)
    b.write(data(owner),lit(9),b.record([item,field(data(owner),9)]))
    result(b,lit(0))

def split_name(c,b,lex,error='FOCA0002'):
    from .leaf_nodes import ncname
    prefix=b.bind(c.empty_string);local=b.bind(lex)
    def colon(bb,ch,i):
        hit=bb.branch(eq(ch,lit(58)));hit.set(prefix,call('slice',lex,lit(0),i))
        ncname(hit,prefix,error)
        start=hit.bind(add1(i));hit.set(local,call('slice',lex,start,op('sub',read(lex),start)))
        hit.body.append(node('break'))
    each(b,lex,colon);ncname(b,local,error)
    return prefix,local


def scope(c):
    if c.program.find("function[@name='elementNamespaces']") is not None:return
    b=c.helper('elementNamespaces',['item']);item=reg('item')
    desc=typed(b,item,NODE);require(b,eq(read(desc),lit(ELEM)))
    nodes=c.step(node('step',axis='namespace',type='namespace'),b,item)
    entries=builder(b);has_xml=b.bind(lit(0))
    def pair(bb,p,u):
        key=bb.bind(box(bb,STR,p))
        named=bb.branch(read(p));named.set(key,box(named,TYPES['NCName'][0],p))
        push(bb,entries,bb.record([key,value(bb,URI,u)]))
    def visit(bb,ns,i):
        n=data(ns);p=field(n,4);pair(bb,p,field(n,6))
        bb.branch(call('string_eq',p,c.string('xml'))).set(has_xml,lit(1))
    each(b,nodes,visit)
    pair(b.branch(op('not',has_xml)),c.string('xml'),c.string('http://www.w3.org/XML/1998/namespace'))
    result(b,finish(b,entries))


def builtin(c,b,name,args):
    if name=='expanded-QName':
        out=b.bind(c.empty);yes=b.branch(read(args[0]));q=typed(yes,single(yes,args[0]),QNAME)
        text=builder(yes)
        for part in (c.string('Q{'),data(q),c.string('}'),read(q)):append(yes,text,part)
        yes.set(out,value(yes,STR,finish(yes,text)));return out
    scope(c)
    table=b.bind(call('elementNamespaces',single(b,args[-1])))
    if name=='in-scope-namespaces':return value(b,MAP,table)
    if name=='in-scope-prefixes':
        keys=builder(b);each(b,table,lambda bb,entry,i:push(bb,keys,box(bb,STR,data(read(entry)))))
        return finish(b,keys)
    if name=='namespace-uri-for-prefix':
        key=box(b,STR,c.string_of(b,args[0]))
        slot=b.bind(call('mapSlot',table,key));out=b.bind(c.empty)
        b.branch(slot).set(out,data(read(table,slot)));return out
    out=b.bind(c.empty);present=b.branch(read(args[0]))
    lex=typed(present,single(present,args[0]),STR)
    prefix,local=split_name(c,present,lex)
    slot=present.bind(call('mapSlot',table,box(present,STR,prefix)))
    require(present,either(slot,op('not',read(prefix))),'FONS0004')
    uri=present.bind(c.empty_string)
    present.branch(slot).set(uri,data(element(data(read(table,slot)),lit(0))))
    present.set(out,value(present,QNAME,present.record([local,uri,prefix])));return out


def construct(c,b,prefixes,uris):
    from .semantic import string_kind
    from .string_types import convert
    def operand(seq):
        atoms=b.bind(call('atomizeSeq',seq))
        require(b,op('le',read(atoms),lit(1)))
        text=b.bind(c.empty_string)
        given=b.branch(read(atoms))
        item=single(given,atoms)
        require(given,string_kind(read(item)))
        given.set(text,call('normalize',data(item)))
        return text
    prefix,uri=operand(prefixes),operand(uris)
    named=b.branch(read(prefix))
    valid=convert(named,'NCName',prefix)
    named.branch(op('not',valid)).bind(op('fail',c.error_number('XQDY0074')))
    matches=lambda s,t:call('string_eq',s,c.string(t))
    reserved=either(matches(prefix,'xmlns'),matches(uri,'http://www.w3.org/2000/xmlns/'))
    xml=op('ne',matches(prefix,'xml'),matches(uri,'http://www.w3.org/XML/1998/namespace'))
    b.branch(either(op('not',read(uri)),either(reserved,xml))).bind(op('fail',c.error_number('XQDY0101')))
    return c.assemble(b,NAMESPACE,False,prefix,c.empty_string,uri,c.empty)


def content(c,b,nodes,owner,tree,desc):
    prefix,uri=field(desc,4),field(desc,6)
    conflict=c.error_number('XQDY0102')
    root=data(owner)
    same_name=call('string_eq',prefix,field(root,8))
    b.branch(both(same_name,op('not',call('string_eq',uri,field(root,5))))).bind(op('fail',conflict))
    # Check all local bindings even when no namespace axis is read later.
    cursor=b.bind(data(nodes))
    loop=b.child(node('while',cursor))
    old=loop.bind(data(read(cursor)))
    same=both(eq(read(old),lit(NAMESPACE)),call('string_eq',prefix,field(old,4)))
    loop.branch(both(same,op('not',call('string_eq',uri,field(old,6))))).bind(op('fail',conflict))
    loop.set(cursor,data(cursor))
    b.bind(call('declareNamespace',nodes,owner,tree,prefix,uri))


def register_copy(c):
    """Append a subtree in preorder and materialize namespace nodes with their new parent."""
    if c.program.find("function[@name='appendNamespaceCopy']") is not None:return
    register(c)
    # A preserved subtree may explicitly undeclare a binding found on its
    # original parent. Only genuinely new parent bindings are inherited.
    b=c.helper('sourceHasPrefix',['rows','parent','prefix'])
    rows,parent,prefix=map(reg,('rows','parent','prefix'))
    pos=b.bind(add1(field(parent,1)));scan=b.child(node('while',op('lt',pos,field(parent,3))))
    child=scan.bind(data(element(rows,pos)));tag=scan.bind(read(child))
    scan.branch(op('not',either(eq(tag,lit(ATTR)),eq(tag,lit(NAMESPACE))))).body.append(node('break'))
    result(scan.branch(both(eq(tag,lit(NAMESPACE)),call('string_eq',field(child,4),prefix))),lit(1))
    scan.set(pos,add1(pos));result(b,lit(0))
    b=c.helper('appendNamespaceCopy',['nodes','tree','parent','source','preserve','inherit','keepTypes'])
    nodes,tree,parent,source,preserve=map(reg,('nodes','tree','parent','source','preserve'))
    src=data(source);rows=b.bind(read(field(src,7)))
    start=b.bind(field(src,1));end=b.bind(field(src,3))
    own=b.bind(both(eq(start,lit(0)),field(field(src,7),1)))
    keep=b.bind(either(preserve,own))
    stack=b.bind(lit(0));owner=b.bind(parent)
    def close(bb):
        bb.write(data(owner),lit(3),read(nodes))
        bb.set(owner,field(stack,2));bb.set(stack,read(stack))

    def visit(bb,i):
        rank=bb.bind(op('add',start,i))
        done=bb.child(node('while',stack))
        done.branch(op('lt',rank,data(stack))).body.append(node('break'))
        close(done)
        old_item=bb.bind(element(rows,rank));old=bb.bind(data(old_item));kind=bb.bind(read(old))
        # Namespace nodes of an element are emitted before its attributes and
        # children. Their parent, identity and bounds describe the new tree.
        sub=bb.branch(op('ne',kind,lit(NAMESPACE)))
        at=sub.bind(read(nodes))
        annotation=op('mul',reg('keepTypes'),field(old,c.annotation_slot)) if c.annotation_slot else None
        desc=c.node_description(sub,[kind,at,owner,add1(at),field(old,4),field(old,5),field(old,6),tree,field(old,8),lit(0)],source=old,any_type=annotation)
        copied=box(sub,NODE,desc);push(sub,nodes,copied)
        elem=sub.branch(eq(kind,lit(ELEM)))
        def declare(block,p,u):
            block.bind(call('declareNamespace',nodes,copied,tree,p,u))
        declare(elem,field(old,8),field(old,5))
        declare(elem,c.string('xml'),c.string('http://www.w3.org/XML/1998/namespace'))
        # Names and attributes keep the bindings needed to interpret them.
        # Source namespace rows supply other local bindings in preserve mode.
        pos=elem.bind(add1(rank));scan=elem.child(node('while',op('lt',pos,field(old,3))))
        row=scan.bind(data(element(rows,pos)));tag=scan.bind(read(row))
        scan.branch(op('not',either(eq(tag,lit(ATTR)),eq(tag,lit(NAMESPACE))))).body.append(node('break'))
        declare(scan.branch(both(eq(tag,lit(ATTR)),read(field(row,8)))),field(row,8),field(row,5))
        declare(scan.branch(both(keep,eq(tag,lit(NAMESPACE)))),field(row,4),field(row,6))
        scan.set(pos,add1(pos))
        # An unprefixed element in no namespace excludes the parent's default.
        bindings=elem.bind(lit(0))
        top_inherits=both(reg('inherit'),op('not',own))
        elem.branch(either(i,top_inherits)).set(bindings,field(data(owner),9))
        inherited=elem.child(node('while',bindings))
        ns=inherited.bind(data(read(bindings)))
        allowed=either(read(field(ns,4)),either(read(field(old,8)),read(field(old,5))))
        wants=inherited.branch(allowed);accept=wants.bind(lit(1))
        nested=wants.branch(both(i,keep))
        nested.set(accept,op('not',call('sourceHasPrefix',rows,data(field(old,2)),field(ns,4))))
        declare(wants.branch(accept),field(ns,4),field(ns,6))
        inherited.set(bindings,data(bindings))
        elem.set(stack,elem.record([stack,field(old,3),owner]));elem.set(owner,copied)
    b.loop(op('sub',end,start),visit)
    close(b.child(node('while',stack)))
    result(b,lit(0))
