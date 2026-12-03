"""Apply XPath function conversion to typed array members and map entries."""
from .ir import call, element, lit, node, op, read
from .semantic import ARRAY, MAP, add1, both, box, data, each, eq, require, result, single, typed, vector_space


def convert_vector(b, source, convert):
    """Allocate a replacement only after the first member changes."""
    target = b.bind(source)
    def visit(block, value, index):
        converted = block.bind(convert(block, value))
        first = block.branch(both(eq(target, source), op('ne', converted, value)))
        first.set(target, vector_space(first, read(source)))
        first.loop(index, lambda body, i: body.write(target, add1(i), element(source, i)))
        block.branch(op('ne', target, source)).write(target, add1(index), converted)
    each(b, source, visit)
    return target


def collection(c, b, item, schema, cast=None):
    array = schema.tag == 'member-type'
    kind = ARRAY if array else MAP
    members = typed(b, item, kind)
    def convert(block, seq, attributes):
        return (cast(block, seq, attributes) if cast is not None
                else c.type_test(node('coerce', **attributes), block, seq))
    value_type = schema[-1].attrib
    if array:
        converted = convert_vector(b, members, lambda block, seq: convert(block, seq, value_type))
    else:
        key_type = dict(schema[0].attrib, occurrence='2')
        keys_changed = b.bind(lit(0))
        def entry(block, pair):
            old_key, old_value = block.bind(read(pair)), block.bind(data(pair))
            key = single(block, convert(block, block.vector([old_key]), key_type))
            seq = convert(block, old_value, value_type)
            block.branch(op('ne', key, old_key)).set(keys_changed, lit(1))
            old = block.bind(pair)
            changed = block.branch(op('not', both(eq(key, old_key), eq(seq, old_value))))
            changed.set(old, changed.record([key, seq]))
            return old
        converted = convert_vector(b, members, entry)
        from .map_index import register
        from .semantic import builder, push
        register(c)
        changed = b.branch(keys_changed)
        seen = builder(changed)
        index = changed.record([lit(0), lit(0), lit(0)])
        def check(block, pair, position):
            slot = block.bind(call('mapAssemblySlot', index, seen, read(pair)))
            require(block, op('not', read(slot)), 'XQDY0137' if cast is not None else 'XPTY0004')
            push(block, seen, pair)
            block.write(slot, lit(0), pair)
        each(changed, converted, check)
    result(b.branch(eq(converted, members)), item)
    return box(b, kind, converted)


def sequence(c, b, source, typ):
    schema = c.unit.find(f"*[@id='{typ}']")
    def convert(block, item):
        return c.operation(block, ('coerce-collection',typ), [item],
                           lambda body, it: collection(c, body, it, schema))
    return convert_vector(b, source, convert)
