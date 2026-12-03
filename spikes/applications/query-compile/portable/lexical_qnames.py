"""Resolve namespace-sensitive QName expressions in their lexical static context."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import BOOL, ERROR_URI, QNAME, UNTYPED, add1, both, data, either, eq, require, result, single, value, xs_string
from .function_names import NAMESPACES
from .namespaces import split_name

PREDEFINED={**NAMESPACES,'err':ERROR_URI,'xml':'http://www.w3.org/XML/1998/namespace',
            'xsi':'http://www.w3.org/2001/XMLSchema-instance'}
SENSITIVE={('fn','parse-QName'),('xs','QName')}


def scope(c,n=None,stylesheet=False):
    if n is not None and 'scopeStart' in n.attrib:
        first=int(n.get('scopeStart'));size=int(n.get('scopeSize'))
        rows=c.unit.find('lexical-scopes')[first:first+size]
    else:
        module=(int(n.get('module',0)) if n is not None else 0) or c.module
        rows=c.modules[module].findall('binding')
    # SXML resolves the first binding of a prefix before the predeclared names.
    bindings={'xml':PREDEFINED['xml']} if stylesheet else dict(PREDEFINED)
    for row in reversed(rows):bindings[row.get('prefix')]=row.get('uri')
    if n is None or 'scopeStart' not in n.attrib:bindings.update(c.enclosing_namespaces)
    return tuple(sorted(bindings.items()))


def trim(c,b,text):
    if c.program.find("function[@name='trimQNameSpace']") is None:
        fn=c.helper('trimQNameSpace',['text']);s=reg('text')
        first=fn.bind(lit(0));last=fn.bind(read(s))
        def space(ch):return either(eq(ch,lit(32)),either(eq(ch,lit(13)),both(op('ge',ch,lit(9)),op('le',ch,lit(10)))))
        left=fn.child(node('while',op('lt',first,last)))
        left.branch(op('not',space(element(s,first)))).body.append(node('break'));left.set(first,add1(first))
        right=fn.child(node('while',op('lt',first,last)))
        right.branch(op('not',space(read(s,last)))).body.append(node('break'));right.set(last,op('sub',last,lit(1)))
        result(fn,call('slice',s,first,op('sub',last,first)))
    return b.bind(call('trimQNameSpace',text))


def lexical(c,b,raw,bindings,parse,constructor=None,strict_eqname=False):
    invalid='XQDY0074' if constructor else ('FOCA0002' if parse else 'FORG0001')
    text=trim(c,b,raw);name=b.bind(text);uri=b.bind(c.empty_string)
    explicit=b.bind(lit(0))
    if parse:
        opened=b.branch(call('slice_eq',text,lit(0),c.string('Q{')))
        opened.set(explicit,lit(1));close=opened.bind(lit(2))
        scan=opened.child(node('while',op('lt',close,read(text))))
        ch=element(text,close);scan.branch(eq(ch,lit(125))).body.append(node('break'))
        require(scan,op('ne',ch,lit(123)),invalid);scan.set(close,add1(close))
        require(opened,op('lt',close,read(text)),invalid)
        opened.set(uri,call('slice',text,lit(2),op('sub',close,lit(2))))
        if constructor:opened.set(uri,call('normalize',uri))
        start=add1(close);opened.set(name,call('slice',text,start,op('sub',read(text),start)))
    prefix,local=split_name(c,b,name,invalid)
    if strict_eqname:
        require(b.branch(explicit),op('not',read(prefix)),invalid)
    implicit=b.branch(op('not',explicit))
    for p,u in bindings:
        if p or not parse or constructor=='element':
            implicit.branch(call('string_eq',prefix,c.string(p))).set(uri,c.string(u))
    require(implicit,either(op('not',read(prefix)),read(uri)),'XQDY0074' if constructor else 'FONS0004')
    if parse and not constructor:require(b,either(op('not',read(prefix)),read(uri)),'FOCA0002')
    return value(b,QNAME,b.record([local,uri,prefix]))


def lower(c,b,seq,bindings,parse=False,test=False,optional=True):
    def convert(bb,s):
        s=bb.bind(call('atomizeSeq',s))
        require(bb,op('le',read(s),lit(1)))
        if optional:result(bb.branch(op('not',read(s))),c.empty)
        it=single(bb,s);k=read(it)
        if not parse:result(bb.branch(eq(k,lit(QNAME))),s)
        require(bb,either(xs_string(k),eq(k,lit(UNTYPED))))
        return lexical(c,bb,data(it),bindings,parse)
    def run(bb,s):
        return c.operation(bb,('parse-qname' if parse else 'cast-qname',bindings,optional),[s],convert)
    if not test:return run(b,seq)
    code=b.bind(lit(0));ok=b.bind(lit(1))
    guard=b.child(node('protect',error=code.get('name')))
    run(guard,seq)
    caught=guard.child(node('handler'));caught.set(ok,lit(0))
    return value(b,BOOL,ok)


def construction_name(c,b,seq,bindings,kind):
    from .semantic import string_kind
    def resolve(bb,s):
        it=single(bb,bb.bind(call('atomizeSeq',s)))
        q=bb.bind(data(it));raw=bb.branch(op('ne',read(it),lit(QNAME)))
        require(raw,string_kind(read(it)))
        parsed=lexical(c,raw,data(it),bindings,True,kind)
        raw.set(q,data(element(parsed,lit(0))))
        return q
    return c.operation(b,('construction-name',kind,bindings),[seq],resolve)


def checked_name(c,b,q,kind):
    from .semantic import field
    def check(bb,q):
        local,uri=read(q),data(q)
        prefix=bb.bind(field(q,2))
        def matches(s,t):return call('string_eq',s,c.string(t))
        xml=bb.bind(matches(uri,PREDEFINED['xml']))
        if kind=='attribute':
            missing=bb.branch(both(op('not',read(prefix)),read(uri)))
            missing.set(prefix,c.string('ns0'));missing.branch(xml).set(prefix,c.string('xml'))
        invalid=either(matches(prefix,'xmlns'),either(matches(uri,'http://www.w3.org/2000/xmlns/'),
                       op('ne',matches(prefix,'xml'),xml)))
        if kind=='attribute':
            invalid=either(invalid,both(op('not',read(prefix)),matches(local,'xmlns')))
        require(bb,op('not',invalid),'XQDY0044' if kind=='attribute' else 'XQDY0096')
        return bb.record([local,uri,prefix]) if kind=='attribute' else q
    return c.operation(b,('check-name',kind),[q],check)
