"""Document-order ID and IDREF selection over the XDM node tape."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import ATTR, DOC, ELEM, NODE, STR, both, box, builder, data, each, either, eq, field, finish, push, result, single, typed

NAMES = {'id','element-with-id','idref'}
ZERO, ONE = lit(0), lit(1)


def tokens(c,b,text):
    from .regex_ops import whitespace_tokens
    return c.operation(b,('identifier-tokens',),[text],
                       lambda bb,s:whitespace_tokens(c,bb,bb.vector([box(bb,STR,s)])))


def selection(c,b,name,args):
    from .map_index import register
    from .string_types import name_char
    register(c)
    if c.program.find("function[@name='isIdToken']") is None:
        check=c.helper('isIdToken',['s'])
        s=reg('s')
        def char(bb,ch,i):
            result(bb.branch(op('not',name_char(ch,i,'NCName'))),ZERO)
        each(check,s,char)
        result(check,op('ne',read(s),ZERO))
    inputs, origin=args
    desc=typed(b,single(b,origin),NODE)
    rows=b.bind(read(field(desc,7)))
    root=data(element(rows,ZERO))
    b.branch(op('ne',read(root),lit(DOC))).bind(op('fail',c.error_number('FODC0001')))
    wanted=builder(b)
    index=b.record([ZERO,ZERO,ZERO])
    def insert(bb,item,_):
        valid=bb.branch(call('isIdToken',data(item)))
        slot=valid.bind(call('mapAssemblySlot',index,wanted,item))
        missing=valid.branch(op('not',read(slot)))
        pair=missing.record([item,ONE])
        push(missing,wanted,pair)
        missing.write(slot,ZERO,pair)
    def collect(bb,item,_):
        if name=='idref':
            token=box(bb,STR,bb.bind(call('normalize',data(item))))
            insert(bb,token,None)
        else:
            each(bb,tokens(c,bb,data(item)),insert)
    each(b,inputs,collect)
    result(b.branch(op('not',read(wanted))),c.empty)
    out=builder(b)
    xml=c.string('http://www.w3.org/XML/1998/namespace')
    def visit(bb,it,_):
        d=bb.bind(data(it))
        kind=read(d)
        candidate=bb.branch(either(eq(kind,lit(ATTR)),eq(kind,lit(ELEM))))
        flags=field(d,10) if c.id_marks else ZERO
        if name=='idref':
            marked=candidate.branch(op('ge',flags,lit(2)))
            def inspect(inner,key,j):
                slot=inner.bind(call('mapAssemblySlot',index,wanted,key))
                hit=inner.branch(read(slot))
                push(hit,out,it)
                hit.body.append(node('break'))
            each(marked,tokens(c,marked,field(d,6)),inspect)
        else:
            xml_id=both(eq(kind,lit(ATTR)),both(call('string_eq',field(d,5),xml),
                                                call('string_eq',field(d,4),c.string('id'))))
            marked=candidate.branch(either(xml_id,op('mod',flags,lit(2))))
            key=box(marked,STR,marked.bind(call('normalize',field(d,6))))
            slot=marked.bind(call('mapAssemblySlot',index,wanted,key))
            exists=marked.branch(read(slot))
            pair=exists.bind(read(slot))
            hit=exists.branch(data(pair))
            answer=hit.bind(field(d,2))
            if name=='id':hit.branch(eq(kind,lit(ELEM))).set(answer,it)
            parent=hit.branch(answer)
            found=parent.branch(eq(read(data(answer)),lit(ELEM)))
            push(found,out,answer)
            found.write(pair,ONE,ZERO)
    each(b,rows,visit)
    selected=finish(b,out)
    if name=='idref':return selected
    return c.operation(b,('document_order',),[selected],c.ordered)
