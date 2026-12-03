"""Lower explicit and contributed map entries with one XDM same-key index."""
from .ir import call, element, lit, node, op, read
from .semantic import (JNODE, MAP, builder, data, each, field, finish, push, require,
                       single, typed, value)


def construct(c, n, env, b):
    entries = builder(b)
    from .map_index import register
    register(c)
    index = b.record([lit(0), lit(0), lit(0)])

    def insert(block, key, seq):
        slot = block.bind(call('mapAssemblySlot', index, entries, key))
        require(block, op('not', read(slot)), 'XQDY0137')
        pair = block.record([key, seq])
        push(block, entries, pair)
        block.write(slot, lit(0), pair)

    def contribute_map(block, item, i):
        pairs = typed(block, item, MAP)
        each(block, pairs, lambda inner, pair, j: insert(inner, read(pair), data(pair)))

    def contribute(block, item, i):
        ordinary = block.branch(op('ne', read(item), lit(JNODE)))
        contribute_map(ordinary, item, i)
        jnode = ordinary.child(node('else'))
        keys, members = field(data(item), 4), field(data(item), 5)
        keyed = jnode.branch(read(keys))
        insert(keyed, element(keys, lit(0)), members)
        each(keyed.child(node('else')), members, contribute_map)

    for key, payload in zip(n[::2], n[1::2], strict=True):
        raw = c.atom(key, env, b)
        if payload.tag == 'absent':
            each(b, raw, contribute)
        else:
            atom = single(b, b.bind(call('atomizeSeq', raw)))
            insert(b, atom, c.atom(payload, env, b))
    return value(b, MAP, finish(b, entries))
