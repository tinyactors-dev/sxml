"""Propagate closed scalar sequences through the checked expression tree."""
from .ir import node

TEXT = ('string', 'untypedAtomic', 'anyURI')


def known(c, operand):
    if operand.tag != 'literal':
        return None
    if operand.get('value') == c.empty.get('value'):
        return ()
    return c.known_sequences.get(operand.get('value'))


def sequence(c, operands):
    items = []
    pointers = []
    for operand in operands:
        source = known(c, operand)
        if source is None:
            return None
        items.extend(source)
        start = int(operand.get('value')) - 1  # Word zero in the pool has arena address two.
        pointers.extend(c.lower.words[start:start + len(source)])
    seq = c.constant_words(pointers)
    c.known_sequences[seq.get('value')] = node('constant', *items)
    return seq


def string(c, value):
    return c.const_seq(node('constant', node('string', hex=value.encode().hex())))


def coerce(c, n, operand):
    items = known(c, operand)
    if items is None:
        return None
    cardinality = 1 if not len(items) else 2 if len(items) == 1 else 4
    if not int(n.get('occurrence')) & cardinality:
        return None
    typ = n.get('type')
    if all(typ == 'item' or x.tag == typ and typ in (*TEXT, 'integer', 'boolean') or
           typ == 'atomic' and x.tag not in ('map','array','named-function') for x in items):
        return operand
    return None


def fold(c, name, args):
    items = [known(c, operand) for operand in args]
    if any(seq is None for seq in items):
        return None
    if name == 'codepoints-to-string' and len(items) == 1:
        from .character_refs import RANGES
        chars = []
        for ch in items[0]:
            if ch.tag != 'integer' or len(ch.get('value')) > 7:
                return None
            cp = int(ch.get('value'))
            if not any(first <= cp <= last for first, last in RANGES):
                return None
            chars.append(chr(cp))
        return string(c, ''.join(chars))
    if name in ('concat', 'string-join'):
        if not all(x.tag in TEXT for seq in items for x in seq):
            return None
        strings = [[bytes.fromhex(x.get('hex')).decode() for x in seq] for seq in items]
        if name == 'concat':
            return string(c, ''.join(s for seq in strings for s in seq))
        if len(strings) == 1:
            return string(c, ''.join(strings[0]))
        if len(strings) == 2 and len(strings[1]) <= 1:
            return string(c, ''.join(strings[1]).join(strings[0]))
    return None
