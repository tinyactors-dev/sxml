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


def collection(c, b, item, schema):
    array = schema.tag == 'member-type'
    kind = ARRAY if array else MAP
    members = typed(b, item, kind)
    value_check = node('coerce', **schema[-1].attrib)
    if array:
        converted = convert_vector(b, members, lambda block, seq: c.type_test(value_check, block, seq))
    else:
        key_check = node('coerce', occurrence='2', **schema[0].attrib)
        keys_changed = b.bind(lit(0))
        def entry(block, pair):
            old_key, old_value = block.bind(read(pair)), block.bind(data(pair))
            key = single(block, c.type_test(key_check, block, block.vector([old_key])))
            seq = c.type_test(value_check, block, old_value)
            block.branch(op('ne', key, old_key)).set(keys_changed, lit(1))
            old = block.bind(pair)
            changed = block.branch(op('not', both(eq(key, old_key), eq(seq, old_value))))
            changed.set(old, changed.record([key, seq]))
            return old
        converted = convert_vector(b, members, entry)
        def check(block, pair, index):
            key = block.bind(read(pair))
            def distinct(body, prior):
                other = read(element(converted, prior))
                require(body, op('not', call('sameMapKey', key, other, lit(0))))
            block.loop(index, distinct)
        each(b.branch(keys_changed), converted, check)
    result(b.branch(eq(converted, members)), item)
    return box(b, kind, converted)


def sequence(c, b, source, typ):
    schema = c.unit.find(f"*[@id='{typ}']")
    def convert(block, item):
        return c.operation(block, ('coerce-collection',typ), [item],
                           lambda body, it: collection(c, body, it, schema))
    return convert_vector(b, source, convert)
