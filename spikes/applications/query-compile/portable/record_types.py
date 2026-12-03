"""Generate type tests and field conversions from SXML's registered record types."""
from .ir import call, element, lit, node, op, read
from .semantic import MAP, add1, collection_box, data, eq, field, require, result, typed


def fields(c, schema):
    for decl in schema:
        name = bytes.fromhex(decl.get('hex')).decode()
        yield c.string_key(name), {'type': decl.get('type'), 'occurrence': decl.get('occurrence')}


def matches(c, b, item, typ):
    schema = c.unit.find(f"record-type[@id='{typ}']")
    result(b.branch(op('ne', read(item), lit(MAP))), lit(0))
    annotation = b.bind(field(item, 2))
    result(b.branch(op('not', annotation)), lit(0))
    if schema.get('any'):
        return lit(1)
    exact = eq(annotation, lit(int(typ.rsplit('-', 1)[1])))
    if schema.get('name') is not None:
        return exact
    result(b.branch(exact), lit(1))
    pairs = data(item)
    result(b.branch(op('ne', read(pairs), lit(len(schema)))), lit(0))
    for key, attributes in fields(c, schema):
        slot = b.bind(call('mapSlot', pairs, key))
        result(b.branch(op('not', slot)), lit(0))
        test = c.type_test(node('instance_of', **attributes), b, data(read(pairs, slot)))
        result(b.branch(op('not', data(element(test, lit(0))))), lit(0))
    return lit(1)


def convert(c, b, item, typ, cast=None):
    schema = c.unit.find(f"record-type[@id='{typ}']")
    pairs = typed(b, item, MAP)
    annotation = field(item, 2)
    if schema.get('any'):
        require(b, annotation)
        return item
    number = lit(int(typ.rsplit('-', 1)[1]))
    result(b.branch(eq(annotation, number)), item)
    entries = []
    present = b.bind(lit(0))
    for key, attributes in fields(c, schema):
        slot = b.bind(call('mapSlot', pairs, key))
        seq = b.bind(c.empty)
        found = b.branch(slot)
        found.set(seq, data(read(pairs, slot)))
        found.set(present, add1(present))
        entries.append((key, attributes, seq))
    if cast is None:
        require(b, eq(present, read(pairs)))
    converted = []
    for key, attributes, seq in entries:
        value = cast(b,seq,attributes) if cast is not None else c.type_test(node('coerce', **attributes), b, seq)
        converted.append(b.record([key, value]))
    return collection_box(b, lit(MAP), b.vector(converted), lit(1), number)
