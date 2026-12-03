"""Checked collection operations. Array members and map values are whole XDM sequences."""
from .ir import call, element, lit, node, op, read, reg
from .integers import numeric
from .semantic import (ARRAY, BOOL, INT, MAP, NEG, STR, add1, append, box, builder, data,
                       each, eq, finish, push, require, result, single, typed, value)

ZERO = lit(0)
ONE = lit(1)


def index_word(b, item, negative_error='FOAY0001'):
    kind = read(item)
    require(b, numeric(kind))
    require(b, op('ne', kind, lit(NEG)), negative_error)
    require(b, eq(kind, lit(INT)), 'FOAY0001')
    return b.bind(data(item))


def descend(c, b, name, sequence, key=None):
    find = key is not None
    symbol = 'findMapEntries' if find else 'flattenArrayMembers'
    if c.program.find(f"function[@name='{symbol}']") is None:
        params = ['out', 'sequence'] + (['key'] if find else [])
        fn = c.helper(symbol, params)
        output = reg('out')

        def visit(block, item, i):
            array = block.branch(eq(read(item), lit(ARRAY)))
            def member(inner, seq, j):
                args = [output, seq] + ([reg('key')] if find else [])
                inner.bind(call(symbol, *args))
            each(array, data(item), member)
            other = array.child(node('else'))
            if find:
                mapping = other.branch(eq(read(item), lit(MAP)))
                def entry(inner, pair, j):
                    matches = inner.branch(call('sameMapKey', read(pair), reg('key'), ZERO))
                    push(matches, output, data(pair))
                    member(inner, data(pair), j)
                each(mapping, data(item), entry)
            else:
                push(other, output, item)

        each(fn, reg('sequence'), visit)
        result(fn, output)
    output = builder(b)
    b.bind(call(symbol, output, sequence, *([key] if find else [])))
    items = finish(b, output)
    return value(b, ARRAY, items) if find else items


def builtin(c, ns, name, args, b):
    arity = len(args)
    if ns not in ('array', 'map') or not arity:
        return None
    sequence = args[0]
    kind = ARRAY if ns == 'array' else MAP
    if name == 'empty' and arity == 1:
        return value(b, BOOL, op('not', read(typed(b, single(b, sequence), kind))))
    if name == 'items' and arity == 1:
        entries = typed(b, single(b, sequence), kind)
        output = builder(b)
        each(b, entries, lambda bb, entry, i: append(bb, output, entry if kind == ARRAY else data(entry)))
        return finish(b, output)
    if ns == 'map':
        if name == 'entry' and arity == 2:
            key = single(b, b.bind(call('atomizeSeq', sequence)))
            return value(b, MAP, b.vector([b.record([key, args[1]])]))
        if name == 'entries' and arity == 1:
            pairs = typed(b, single(b, sequence), MAP)
            output = builder(b)
            each(b, pairs, lambda bb, pair, i: push(bb, output, box(bb, MAP, bb.vector([pair]))))
            return finish(b, output)
        if name == 'find' and arity == 2:
            return descend(c, b, name, sequence, single(b, b.bind(call('atomizeSeq', args[1]))))
    if ns == 'array':
        if name == 'flatten' and arity == 1:
            return descend(c, b, name, sequence)
        if name == 'split' and arity == 1:
            members = typed(b, single(b, sequence), ARRAY)
            output = builder(b)
            each(b, members, lambda bb, member, i: push(bb, output, box(bb, ARRAY, bb.vector([member]))))
            return finish(b, output)
        if name == 'get' and arity == 3:
            arr = typed(b, single(b, sequence), ARRAY)
            index = single(b, args[1])
            require(b, numeric(read(index)))
            out = b.bind(args[2])
            word = b.branch(eq(read(index), lit(INT)))
            position = data(index)
            valid = word.branch(op('and', position, op('le', position, read(arr))))
            valid.set(out, read(arr, position))
            return out
    return None
