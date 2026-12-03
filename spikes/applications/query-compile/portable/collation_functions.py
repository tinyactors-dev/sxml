"""Generate binary keys and whole-token matching for supported XPath collations."""
from .ir import call, element, lit, node, op, read
from .semantic import (BASE64, BOOL, COLLATIONS, add1, data, each, either, eq, require,
                       single, string_kind, value, vector_space)


def string_arg(b, item):
    require(b, string_kind(read(item)))
    return data(item)


def folded(b, text, mode):
    result = b.bind(text)
    b.branch(mode).set(result, call('foldForCollation', text, mode))
    return result


def builtin(c, name, args, b, default):
    if name == 'collation-available':
        uri = string_arg(b, single(b, args[0]))
        recognized = lit(0)
        for supported in COLLATIONS:
            recognized = either(recognized, call('string_eq', uri, c.string(supported)))
        return value(b, BOOL, recognized)

    explicit = len(args) == (2 if name == 'collation-key' else 3)
    mode = c.collation(b, args[-1] if explicit else None, default)
    if name == 'collation-key':
        text = folded(b, string_arg(b, single(b, args[0])), mode)
        # Non-UCA collations have one primary weight per folded scalar.
        # SXML stores scalar + 1 in three big-endian bytes.
        out = vector_space(b, op('mul', read(text), lit(3)))
        def encode(block, scalar, index):
            offset = block.bind(op('mul', index, lit(3)))
            weight = block.bind(add1(scalar))
            for pos, divisor in enumerate((65536, 256, 1), 1):
                block.write(out, op('add', offset, lit(pos)),
                            op('mod', op('div', weight, lit(divisor)), lit(256)))
        each(b, text, encode)
        return value(b, BASE64, out)

    # Normalize only XML whitespace. A normalized multi-word needle cannot
    # equal a single token under any of the supported collations.
    needle = folded(b, b.bind(call('normalize', string_arg(b, single(b, args[1])))), mode)
    found = b.bind(lit(0))
    present = b.branch(read(needle))
    def inspect(block, item, unused):
        text = block.bind(call('normalize', string_arg(block, item)))
        start = block.bind(lit(0))
        words = block.child(node('while', op('lt', start, read(text))))
        stop = words.bind(start)
        chars = words.child(node('while', op('lt', stop, read(text))))
        chars.branch(eq(element(text, stop), lit(32))).body.append(node('break'))
        chars.set(stop, add1(stop))
        word = words.bind(call('slice', text, start, op('sub', stop, start)))
        same = words.branch(call('string_eq', folded(words, word, mode), needle))
        same.set(found, lit(1))
        same.body.append(node('break'))
        words.set(start, add1(stop))
        block.branch(found).body.append(node('break'))
    each(present, args[0], inspect)
    return value(b, BOOL, found)
