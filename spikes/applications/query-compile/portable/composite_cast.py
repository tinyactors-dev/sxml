"""Cast sequences to the map, array, record and generalized atomic types of XPath 4.0."""
from .ir import call, element, lit, node, op, read
from .semantic import BOOL, ERRORS, UNTYPED, data, either, eq, fail, require, result, single, value, xs_string
from .collection_coercion import collection, convert_vector
from .implicit import atomic


def handles(typ):
    return typ in ('map','array','numeric') or typ.startswith(('member-type-','entry-type-','record-type-','choice-','enum-'))


def atomic_cast(c,b,item,typ,bindings):
    seq=b.vector([item])
    if typ=='qname':
        from .lexical_qnames import lower
        return single(b,lower(c,b,seq,bindings,optional=False))
    if typ.startswith('enum-'):
        text=single(b,c.cast(node('cast',type='string'),b,seq))
        require(b,c.matches_type(b,text,node('type',type=typ)),'FORG0001')
        return text
    if typ=='numeric':
        result(b.branch(c.matches_type(b,item,node('type',type=typ))),item)
        typ='double'
    if typ.startswith('choice-'):
        # String and untyped input try the declared member order. An atomic
        # value of another primitive type can retain its existing member type.
        other=b.branch(op('not',either(xs_string(read(item)),eq(read(item),lit(UNTYPED)))))
        members=c.unit.find(f"choice[@id='{typ}']")
        for member in members:
            if not member.get('type').startswith(('choice-','enum-')):
                result(other.branch(c.matches_type(other,item,member)),item)
        code=b.bind(lit(ERRORS['XPTY0004'] if len(members) else ERRORS['FORG0001']))
        for member in members:
            caught=b.bind(lit(0))
            converted=b.bind(lit(0))
            attempt=b.child(node('protect',error=caught.get('name')))
            attempt.set(converted,cast_atomic(c,attempt,item,member.get('type'),bindings))
            handler=attempt.child(node('handler'))
            handler.set(converted,lit(0))
            handler.branch(op('ne',caught,lit(ERRORS['XPTY0004']))).set(code,lit(ERRORS['FORG0001']))
            result(b.branch(converted),converted)
        return op('fail',code)
    if typ=='atomic':return item
    return single(b,c.cast(node('cast',type=typ),b,seq))


def cast_atomic(c,b,item,typ,bindings):
    return c.operation(b,('cast-atomic-item',typ,bindings),[item],
                       lambda body,it:atomic_cast(c,body,it,typ,bindings))


def part(c,b,item,typ,bindings):
    def members(body,seq,attributes):
        return sequence(c,body,seq,attributes['type'],int(attributes['occurrence']),bindings)
    if typ.startswith('record-type-'):
        from .record_types import convert
        return convert(c,b,item,typ,members)
    result(b.branch(c.matches_type(b,item,node('type',type=typ))),item)
    if typ.startswith(('member-type-','entry-type-')):
        return collection(c,b,item,c.unit.find(f"*[@id='{typ}']"),members)
    if atomic(c,typ):
        atom=single(b,b.bind(call('atomizeSeq',b.vector([item]))))
        return cast_atomic(c,b,atom,typ,bindings)
    return fail('XPTY0004')


def sequence(c,b,seq,typ,occ,bindings):
    if typ=='none':
        require(b,op('not',read(seq)))
        return seq
    if c.jnodes and (typ in ('array','map') or typ.startswith(('member-type-','entry-type-','record-type-'))):
        from .jnodes import unwrap
        seq=unwrap(c,b,seq,typ)
    if not occ & 1:require(b,read(seq))
    if not occ & 4:require(b,op('le',read(seq),lit(1)))
    if typ=='item':return seq
    return convert_vector(b,seq,lambda bb,it:c.operation(bb,('cast-part',typ,bindings),[it],
                          lambda body,item:part(c,body,item,typ,bindings)))


def lower(c,b,seq,n,bindings):
    typ=n.get('type')
    optional=n.get('optional')=='1'
    def run(body,source):
        if atomic(c,typ):
            items=body.bind(call('atomizeSeq',source))
            if optional:result(body.branch(op('not',read(items))),c.empty)
            it=single(body,items)
            return body.vector([cast_atomic(c,body,it,typ,bindings)])
        return sequence(c,body,source,typ,3 if optional else 2,bindings)
    def convert(block):
        return c.operation(block,('general-cast',typ,optional,bindings),[seq],run)
    if n.tag=='cast':return convert(b)
    ok=b.bind(lit(1));code=b.bind(lit(0))
    guard=b.child(node('protect',error=code.get('name')))
    convert(guard)
    caught=guard.child(node('handler'))
    caught.set(ok,lit(0))
    return value(b,BOOL,ok)
