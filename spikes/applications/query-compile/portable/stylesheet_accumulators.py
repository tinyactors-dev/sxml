"""Per-tree applicability and copy correspondence for grounded XSLT accumulators."""
from .ir import element, lit, node, op, read
from .semantic import DOC, INT, NODE, both, builder, data, each, eq, field, finish, push, single, typed
from .stylesheet_keys import context, index

ZERO = lit(0)
SCOPE = 2
ORIGINAL = 3


def entry(c, b, table, subject, create=False):
    pool = context(c, b)
    head = b.bind(field(pool, table))
    row = b.bind(head)
    search = b.child(node('while', row))
    search.branch(eq(data(row), subject)).body.append(node('break'))
    search.set(row, read(row))
    if create:
        fresh = b.branch(op('not', row))
        fresh.set(row, fresh.record([head, subject, c.empty]))
        fresh.write(pool, lit(table), row)
    return row


def values(c, b, number, root, build, active):
    document = typed(b, single(b, root), NODE)
    scope = entry(c, b, SCOPE, document)
    check = b.branch(scope)
    idx = typed(check, single(check, number), INT)
    allowed = check.bind(ZERO)
    def test(bb, item, _):
        found = bb.branch(eq(data(item), idx))
        found.set(allowed, lit(1))
        found.body.append(node('break'))
    each(check, field(scope, 2), test)
    check.branch(op('not', allowed)).bind(op('fail', c.error_number('XTDE3362')))
    return index(c, b, number, root, build, active, 'accumulator')


def lower(c, b, name, seq, other=None):
    if name=='accumulator-scope':
        row = entry(c, b, SCOPE, typed(b, single(b, seq), NODE), True)
        b.write(row, lit(2), other)
        return c.empty
    if name=='accumulator-original':
        row = entry(c, b, ORIGINAL, typed(b, single(b, seq), NODE))
        out = b.bind(c.empty)
        b.branch(row).set(out, field(row, 2))
        return out
    if name=='accumulator-link':
        def link(bb, copy, i):
            within = bb.branch(op('lt', i, read(other)))
            original = within.bind(element(other, i))
            nodes = within.branch(both(eq(read(copy), lit(NODE)), eq(read(original), lit(NODE))))
            row = entry(c, nodes, ORIGINAL, data(copy), True)
            nodes.write(row, lit(2), nodes.vector([original]))
        each(b, seq, link)
        return seq
    if name=='scoped-source-documents':
        out = builder(b)
        def copy(bb, doc, _):
            desc = typed(bb, doc, NODE)
            base = field(field(desc, 7), 2) if c.observes_base else None
            copy = single(bb, c.assemble(bb, DOC, True, c.empty_string, c.empty_string,
                                          c.empty_string, bb.vector([doc]), base=base))
            row = entry(c, bb, SCOPE, data(copy), True)
            bb.write(row, lit(2), other)
            push(bb, out, copy)
        each(b, seq, copy)
        return finish(b, out)
    raise ValueError('unknown accumulator operation '+name)
