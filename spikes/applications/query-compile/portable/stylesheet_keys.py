"""Evaluation-local XSLT indexes over the checked stylesheet's build functions."""
from .ir import call, lit, node, op, read
from .semantic import (BOOL, CODEPOINT, INT, NODE, QNAME, STR, box, builder, data,
                       each, eq, field, finish, push, result, single, string_kind, typed, value)

ZERO = lit(0)
ONE = lit(1)


def key_name(c, b, seq, bindings, error='XTDE1260'):
    from .lexical_qnames import lexical
    def resolve(fn, s):
        it = single(fn, s)
        result(fn.branch(eq(read(it), lit(QNAME))), s)
        invalid = c.error_number(error)
        fn.branch(op('not', string_kind(read(it)))).bind(op('fail', invalid))
        code = fn.bind(ZERO)
        out = fn.bind(c.empty)
        guard = fn.child(node('protect', error=code.get('name')))
        guard.set(out, lexical(c, guard, data(it), bindings, True, strict_eqname=True))
        caught = guard.child(node('handler'))
        # Preserve the arena exhaustion signal used by bounded host retries.
        caught.branch(eq(code, lit(2))).bind(op('fail', code))
        caught.bind(op('fail', invalid))
        return out
    return c.operation(b, ('stylesheet-name', bindings, error), [seq], resolve)


def context(c, b):
    cell = b.bind(field(c.state, c.key_slot))
    fresh = b.branch(op('not', cell))
    fresh.set(cell, fresh.record([ZERO, ZERO, ZERO, ZERO]))
    fresh.write(c.state, lit(c.key_slot), cell)
    return cell


def intern_tuple(c, b, items):
    from .map_index import register
    register(c)
    pool = context(c, b)
    current = b.bind(data(pool))
    def trie_node(bb):
        return bb.record([builder(bb), bb.record([ZERO,ZERO,ZERO])])
    new = b.branch(op('not', current))
    new.set(current, trie_node(new))
    new.write(pool, ONE, current)
    def descend(bb, key, _):
        entries, index = read(current), data(current)
        slot = bb.bind(call('mapAssemblySlot', index, entries, key))
        pair = bb.bind(read(slot))
        missing = bb.branch(op('not', pair))
        missing.set(pair, missing.record([key, trie_node(missing)]))
        push(missing, entries, pair)
        missing.write(slot, ZERO, pair)
        bb.set(current, data(pair))
    each(b, items, descend)
    return value(b, INT, current)


def normalize(c, b, values, uri, composite):
    mode = b.bind(ZERO)
    raw = c.string_of(b, uri)
    given = b.branch(read(raw))
    given.set(mode, c.collation(given, uri, CODEPOINT))
    keys = builder(b)
    def one(bb, item, _):
        atom = bb.bind(item)
        textual = bb.branch(string_kind(read(item)))
        text = textual.bind(data(item))
        textual.branch(mode).set(text, call('foldForCollation', text, mode))
        textual.set(atom, box(textual, STR, text))
        push(bb, keys, atom)
    each(b, values, one)
    normalized = finish(b, keys)
    tuple_key = b.branch(typed(b, single(b, composite), BOOL))
    result(tuple_key, intern_tuple(c, tuple_key, normalized))
    return normalized


def index(c, b, number, root, build, active, kind='key'):
    pool = context(c, b)
    head = b.bind(read(pool))
    row = b.bind(head)
    document = typed(b, single(b, root), NODE)
    idx = typed(b, single(b, number), INT)
    discriminator = lit(int(kind == 'accumulator'))
    search = b.child(node('while', row))
    same_kind = search.branch(eq(field(row, 1), discriminator))
    same_number = same_kind.branch(eq(field(row, 2), idx))
    same_number.branch(eq(field(row, 3), document)).body.append(node('break'))
    search.set(row, read(row))
    new = b.branch(op('not', row))
    new.set(row, new.record([head, discriminator, idx, document, ZERO, ZERO]))
    new.write(pool, ZERO, row)
    state = b.bind(field(row, 4))
    result(b.branch(eq(state, lit(2))), field(row, 5))
    cycle = c.error_number('XTDE0640' if kind == 'key' else 'XTDE3400')
    b.branch(eq(state, ONE)).bind(op('fail', cycle))
    b.write(row, lit(4), ONE)
    code = b.bind(ZERO)
    computed = b.bind(c.empty)
    attempt = b.child(node('protect', error=code.get('name')))
    c.invocations.add(1)
    computed_item = single(attempt, build)
    attempt.set(computed, call('invoke1', c.state, active, computed_item, root))
    caught = attempt.child(node('handler'))
    caught.write(row, lit(4), ZERO)
    caught.bind(op('fail', code))
    b.write(row, lit(5), computed)
    b.write(row, lit(4), lit(2))
    return computed
