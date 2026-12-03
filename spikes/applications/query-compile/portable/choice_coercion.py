"""Generate ordered function conversion for choices that include non-atomic types."""
from .ir import lit, node, op
from .semantic import append, builder, each, fail, field, finish, result


def convert(c,b,item,typ):
    members=c.unit.find(f"choice[@id='{typ}']")
    seq=b.vector([item])

    def alternative(block,member):
        name=member.get('type')
        return c.operation(block,('choice-alternative',name),[seq],
                           lambda fn,s:c.type_test(node('coerce',type=name,occurrence=7),fn,s))

    for member in members:
        matched=b.branch(c.matches_type(b,item,member))
        result(matched,alternative(matched,member))
    if not len(members):
        return fail('XPTY0004')

    # Keep the first conversion failure if no alternative succeeds. Scratch
    # failures belong to the trial and must not escape through an outer catch.
    slots=[i for i in (c.error_slot,c.location_slot) if i]
    original=[b.bind(field(c.state,i)) for i in slots]
    first_payload=[b.bind(lit(0)) for i in slots]
    first_code=b.bind(lit(0))
    for index,member in enumerate(members):
        code=b.bind(lit(0));converted=b.bind(lit(0))
        attempt=b.child(node('protect',error=code.get('name')))
        attempt.set(converted,alternative(attempt,member))
        caught=attempt.child(node('handler'))
        if index==0:
            caught.set(first_code,code)
            for slot,saved in zip(slots,first_payload):
                caught.set(saved,field(c.state,slot))
        for slot,saved in zip(slots,original):
            caught.write(c.state,lit(slot),saved)
        result(b.branch(op('not',code)),converted)
    for slot,saved in zip(slots,first_payload):
        b.write(c.state,lit(slot),saved)
    return op('fail',first_code)


def sequence(c,b,source,typ):
    out=builder(b)
    def one(block,item,index):
        converted=c.operation(block,('coerce-choice-item',typ),[item],lambda fn,it:convert(c,fn,it,typ))
        append(block,out,converted)
    each(b,source,one)
    return finish(b,out)
