"""Keep integer ranges compact when a consumer can observe their extent directly."""
from .ir import call, element, lit, node, op, read
from .integers import numeric
from .semantic import (BOOL, INT, add1, both, box, data, eq, field, require, single,
                       value, vector_space)

UNARY = {'count', 'empty', 'exists', 'head', 'foot'}
EDGES = {'starts-with-subsequence', 'ends-with-subsequence'}
SEARCH = EDGES | {'contains-subsequence'}


def candidates(functions):
    selected = set()
    for function in functions:
        slots = set()
        for n in function.iter('static_call'):
            if n.get('namespace') != 'fn':
                continue
            name = n.get('builtin')
            if name in UNARY or name in SEARCH and len(n) == 2:
                slots.update(arg.get('id') for arg in n if arg.tag == 'slot')
        for binding in function.iter('let'):
            if binding.get('slot') in slots and binding[0].tag == 'binary' and binding[0].get('op') == 'range':
                selected.add(binding[0])
    return selected


def make(c, b, lower, upper):
    # The descriptor holds first, last, count (all XDM integers) and an
    # initially absent materialized vector. Validate at the producer site.
    lower, upper = (b.bind(call('atomizeSeq', seq)) for seq in (lower, upper))
    zero = c.integer_literal(0)
    first, last, size = [b.bind(zero) for _ in range(3)]
    present = b.branch(both(read(lower), read(upper)))
    lo, hi = single(present, lower), single(present, upper)
    require(present, both(numeric(read(lo)), numeric(read(hi))))
    ascending = present.branch(op('le', call('integerOrder', lo, hi), lit(1)))
    ascending.set(first, c.base_integer(ascending, lo))
    ascending.set(last, c.base_integer(ascending, hi))
    difference = ascending.bind(call('integerOp', lit(1), hi, lo))
    ascending.set(size, call('integerOp', lit(0), difference, c.integer_literal(1)))
    return b.record([first, last, size, lit(0)])


def window(c, b, start, length):
    out = vector_space(b, length)
    def item(block, index):
        it = block.bind(call('integerOp', lit(0), start, box(block, INT, index)))
        block.write(out, add1(index), it)
    b.loop(length, item)
    return out


def materialize(c, b, span):
    cached = b.bind(field(span, 3))
    missing = b.branch(op('not', cached))
    size = field(span, 2)
    missing.branch(op('ne', read(size), lit(INT))).bind(op('fail', lit(2)))
    missing.set(cached, window(c, missing, read(span), data(size)))
    missing.write(span, lit(3), cached)
    return cached


def consume(c, n, env, b):
    name = n.get('builtin')
    if n.get('namespace') != 'fn' or name not in UNARY | SEARCH:
        return None
    spans = [env.get(arg.get('id')) if arg.tag == 'slot' else None for arg in n]
    spans = [span if span in c.range_values else None for span in spans]
    span = spans[0] if spans else None
    if span is None:
        return None
    size = field(span, 2)
    nonempty = op('ne', call('integerOrder', size, c.integer_literal(0)), lit(1))
    if name in UNARY and len(n) == 1:
        if name == 'count': return b.vector([size])
        if name in ('empty', 'exists'):
            return value(b, BOOL, nonempty if name == 'exists' else op('not', nonempty))
        out = b.bind(c.empty)
        yes = b.branch(nonempty)
        yes.set(out, yes.vector([read(span) if name == 'head' else field(span, 1)]))
        return out
    if name not in SEARCH or len(n) != 2:
        return None
    if spans[1] is not None:
        needle = spans[1]
        empty = eq(call('integerOrder', field(needle, 2), c.integer_literal(0)), lit(1))
        first = call('integerOrder', read(span), read(needle))
        last = call('integerOrder', field(span, 1), field(needle, 1))
        left = eq(first, lit(1)) if name == 'starts-with-subsequence' else op('le', first, lit(1))
        right = eq(last, lit(1)) if name == 'ends-with-subsequence' else op('ge', last, lit(1))
        from .semantic import either
        return value(b, BOOL, either(empty, both(nonempty, both(left, right))))
    if name not in EDGES:
        return None
    needle = c.atom(n[1], env, b)
    length = read(needle)
    fits = op('ge', call('integerOrder', size, box(b, INT, length)), lit(1))
    found = b.bind(lit(0))
    yes = b.branch(fits)
    start = read(span)
    if name == 'ends-with-subsequence':
        offset = yes.bind(call('integerOp', lit(1), size, box(yes, INT, length)))
        start = yes.bind(call('integerOp', lit(0), start, offset))
    from .subsequence_search import search
    result = search(c, yes, name, [window(c, yes, start, length), needle], c.default_collation(n))
    yes.set(found, data(element(result, lit(0))))
    return value(b, BOOL, found)
