"""Describe the observable sequence and item types of compiled XDM values."""
from .ir import call, lit, node, op, read
from .semantic import (ARRAY, DEC, CLOSURE, JNODE, MAP, NODE, QNAME, STR, TAGS,
                       append, builder, data, each, eq, field, finish, push, result, value)
from .integer_types import TYPES as INTEGERS
from .string_types import TYPES as STRINGS


def item_type(c,b,item):
    from .calendar_values import TAGS as calendars
    from .durations import TAGS as durations
    from .integers import numeric
    k=b.bind(read(item))
    integer=b.branch(numeric(k))
    if c.integer_annotations:
        annotation=field(item,2)
        for name,(tag,*_) in INTEGERS.items():
            result(integer.branch(eq(annotation,lit(tag))),c.string('xs:'+name))
    result(integer,c.string('xs:integer'))
    native=b.branch(eq(k,lit(NODE)))
    node_names=('document-node()','element()','attribute()','text()','comment()','processing-instruction()','namespace-node()')
    for i,name in enumerate(node_names):result(native.branch(eq(read(data(item)),lit(i))),c.string(name))
    if c.record_annotations:
        record=b.branch(eq(k,lit(MAP)))
        for schema in c.unit.findall('record-type[@name]'):
            name='Q{'+schema.get('uri','')+'}'+schema.get('name')
            result(record.branch(eq(field(item,2),lit(int(schema.get('id').rsplit('-',1)[1])))),c.string(name))
    for tag,name in [(JNODE,'jnode()'),(CLOSURE,'fn(*)'),(ARRAY,'array(*)'),(MAP,'map(*)')]:
        result(b.branch(eq(k,lit(tag))),c.string(name))
    atomic={name:tag for name,tag in TAGS.items() if tag not in (ARRAY,MAP,QNAME)}
    atomic.update({'QName':QNAME, 'decimal':DEC, **{name:tags[0] for name,tags in STRINGS.items()}, **calendars, **durations})
    for name,tag in atomic.items():
        result(b.branch(eq(k,lit(tag))),c.string('xs:'+name))
    return op('fail',c.error_number('XPTY0004'))


def sequence_type(c,b,seq):
    empty=b.branch(op('not',read(seq)))
    result(empty,value(empty,STR,c.string('empty-sequence()')))
    seen=builder(b)
    def collect(bb,item,index):
        name=c.operation(bb,('item-type-name',),[item],lambda unit,v:item_type(c,unit,v))
        # Names are constants in the interned string pool.
        cursor=bb.bind(data(seen))
        loop=bb.child(node('while',cursor))
        loop.branch(eq(read(cursor),name)).body.append(node('break'))
        loop.set(cursor,data(cursor))
        push(bb.branch(op('not',cursor)),seen,name)
    each(b,seq,collect)
    names=finish(b,seen)
    chars=builder(b)
    many=op('gt',read(names),lit(1))
    push(b.branch(many),chars,lit(40))
    def append_name(bb,name,index):
        push(bb.branch(index),chars,lit(124))
        append(bb,chars,name)
    each(b,names,append_name)
    push(b.branch(many),chars,lit(41))
    push(b.branch(op('gt',read(seq),lit(1))),chars,lit(43))
    return value(b,STR,finish(b,chars))
