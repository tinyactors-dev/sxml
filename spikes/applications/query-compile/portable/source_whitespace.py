"""Generate XSLT source-document preparation from sealed stylesheet name tests."""
from .ir import call, element, lit, node, op, read
from .semantic import ATTR, DOC, ELEM, TEXT, add1, both, data, each, either, eq, field, result, vector_space


def prepare(c, b, items, rules):
    if not any(rule.get('strip') == '1' for rule in rules):
        return items
    return c.operation(b, ('strip-source-whitespace',), [items],
                       lambda block, source: compact(c, block, source, rules))


def compact(c, b, source, rules):
    # Stable sort leaves declaration order as the last tie-breaker.
    rules = sorted(rules, key=lambda r: (int(r.get('precedence')),
                                         int('uri' in r.attrib) + int('name' in r.attrib)))
    length = b.bind(read(source))
    ranks = vector_space(b, add1(length))
    offsets = vector_space(b, add1(length))
    strip = vector_space(b, length)
    preserve = vector_space(b, length)
    kept = b.bind(lit(0))
    characters = b.bind(lit(0))

    def classify(bb, item, i):
        d = bb.bind(data(item))
        kind, parent, text = read(d), field(d, 2), field(d, 6)
        bb.write(ranks, add1(i), kept)
        bb.write(offsets, add1(i), characters)
        bb.write(strip, add1(i), lit(0))
        bb.write(preserve, add1(i), lit(0))
        elem = bb.branch(eq(kind, lit(ELEM)))
        parent_rank = field(data(parent), 1)
        elem.write(preserve, add1(i), element(preserve, parent_rank))
        for rule in rules:
            tests = [call('string_eq', field(d, pos), c.string(rule.get(key)))
                     for key, pos in [('name', 4), ('uri', 5)] if key in rule.attrib]
            match = elem if not tests else elem.branch(both(*tests) if len(tests) == 2 else tests[0])
            match.write(strip, add1(i), lit(int(rule.get('strip'))))

        attr = bb.branch(eq(kind, lit(ATTR)))
        space = attr.branch(both(call('string_eq', field(d, 4), c.string('space')),
                                 call('string_eq', field(d, 5), c.string('http://www.w3.org/XML/1998/namespace'))))
        for lexical, flag in [('preserve', 1), ('default', 0)]:
            space.branch(call('string_eq', text, c.string(lexical))).write(preserve, add1(parent_rank), lit(flag))

        keep = bb.bind(lit(1))
        leaf = bb.branch(eq(kind, lit(TEXT)))
        check = leaf.branch(both(element(strip, parent_rank), op('not', element(preserve, parent_rank))))
        check.set(keep, lit(0))
        def nonspace(loop, char, j):
            ws = either(eq(char, lit(32)), either(eq(char, lit(13)),
                        both(op('ge', char, lit(9)), op('le', char, lit(10)))))
            significant = loop.branch(op('not', ws))
            significant.set(keep, lit(1))
            significant.body.append(node('break'))
        each(check, text, nonspace)
        leaf.branch(keep).set(characters, op('add', characters, read(text)))
        bb.set(kept, op('add', kept, keep))

    each(b, source, classify)
    result(b.branch(eq(kept, length)), source)
    b.write(ranks, add1(length), kept)
    b.write(offsets, add1(length), characters)
    content = vector_space(b, characters)
    def collect(bb, item, i):
        start, end = element(offsets, i), element(offsets, add1(i))
        copy = bb.branch(op('gt', end, start))
        copy.body.append(node('copy-words', op('add', content, start), field(data(item), 6), op('sub', end, start)))
    each(b, source, collect)

    def rebuild(bb, item, i):
        rank = bb.bind(element(ranks, i))
        keep = bb.branch(op('gt', element(ranks, add1(i)), rank))
        d = keep.bind(data(item))
        end = keep.bind(field(d, 3))
        keep.write(d, lit(1), rank)
        keep.write(d, lit(3), element(ranks, end))
        container = keep.branch(either(eq(read(d), lit(DOC)), eq(read(d), lit(ELEM))))
        start, stop = element(offsets, i), element(offsets, end)
        container.write(d, lit(6), call('slice', content, start, op('sub', stop, start)))
        keep.write(source, add1(rank), item)
    each(b, source, rebuild)
    b.write(source, lit(0), kept)
    return source
