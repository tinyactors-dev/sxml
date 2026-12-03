"""Generate namespace rows retained by observable element construction."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ELEM, MAP, NODE, NAMESPACE, QNAME, STR, URI, add1, append, both, box,
                       builder, data, each, either, eq, field, finish, push, require, result, single, typed, value)
from .string_types import TYPES


def register(c):
    if c.program.find("function[@name='declareNamespace']") is not None:return
    b=c.helper('declareNamespace',['nodes','owner','tree','prefix','uri'])
    nodes,owner,tree,prefix,uri=map(reg,['nodes','owner','tree','prefix','uri'])
    result(b.branch(op('not',read(uri))),lit(0))
    link=b.bind(data(nodes))
    loop=b.child(node('while',link))
    old=loop.bind(data(read(link)))
    result(loop.branch(both(eq(read(old),lit(NAMESPACE)),
                            call('string_eq',field(old,4),prefix))),lit(0))
    loop.set(link,data(link))
    rank=b.bind(read(nodes))
    desc=b.record([lit(NAMESPACE),rank,owner,add1(rank),prefix,c.empty_string,uri,tree,c.empty_string])
    push(b,nodes,box(b,NODE,desc));result(b,lit(0))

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
