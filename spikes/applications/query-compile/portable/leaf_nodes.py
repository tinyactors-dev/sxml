"""Checked computed comment and processing-instruction constructors."""
from .ir import call, element, lit, node, op, read
from .semantic import (COMMENT, PI, add1, append, both, builder, data,
                       each, either, eq, string_kind, finish, push, require, single)

def ncname(b,name,error):
    require(b,read(name),error)
    from .string_types import name_char
    each(b,name,lambda bb,ch,i:require(bb,name_char(ch,i,'NCName'),error))

def joined_text(c,b,atoms):
    def lower(block,seq):
        from .semantic import result
        result(block.branch(eq(read(seq),lit(1))),call('itemText',element(seq,lit(0))))
        buf=builder(block)
        def join(bb,it,i):
            push(bb.branch(i),buf,lit(32))
            append(bb,buf,bb.bind(call('itemText',it)))
        each(block,seq,join)
        return finish(block,buf)
    return c.operation(b,('joined-node-text',),[atoms],lower)


def construct(c,n,env,b):
    kind=COMMENT if n.tag=='comment_constructor' else PI
    name=c.empty_string
    if kind==PI:
        it=single(b,b.bind(call('atomizeSeq',c.atom(n[0],env,b))));require(b,string_kind(read(it)))
        name=b.bind(call('normalize',data(it)))
        ncname(b,name,'XQDY0041');require(b,op('not',call('string_eq',call('asciiFold',name),c.string('xml'))),'XQDY0064')
    atoms=b.bind(call('atomizeSeq',c.atom(n[1],env,b)))
    text=joined_text(c,b,atoms)
    end=c.string('--' if kind==COMMENT else '?>')
    def validate(bb,i):require(bb,op('not',call('slice_eq',text,i,end)),'XQDY0072' if kind==COMMENT else 'XQDY0026')
    b.loop(read(text),validate)
    if kind==COMMENT:require(b,op('not',both(read(text),eq(read(text,read(text)),lit(45)))),'XQDY0072')
    else:
        pos=b.bind(lit(0));scan=b.child(node('while',op('lt',pos,read(text))));ch=scan.bind(element(text,pos))
        ws=either(eq(ch,lit(32)),either(eq(ch,lit(13)),both(op('ge',ch,lit(9)),op('le',ch,lit(10)))))
        scan.branch(op('not',ws)).body.append(node('break'));scan.set(pos,add1(pos))
        text=b.bind(call('slice',text,pos,op('sub',read(text),pos)))
    return c.assemble(b,kind,False,name,c.empty_string,text,c.empty)
