"""Bridge duration values to the compiler's ordinary XQuery duration module."""
from .ir import call, element, lit, node, op, read
from .semantic import STR, UNTYPED, both, box, data, either, eq, field, require, single, value, xs_string

TAGS = {'duration':28, 'yearMonthDuration':29, 'dayTimeDuration':30}
PARTS = {'years', 'months', 'days', 'hours', 'minutes', 'seconds'}


def duration_kind(k):
    return both(op('ge', k, lit(28)), op('le', k, lit(30)))


def needed(n):
    name = n.get('builtin', n.get('name', ''))
    return (n.tag in TAGS or n.get('type') in TAGS or n.get('namespace') == 'xs' and name in TAGS
            or n.get('namespace') == 'fn' and name.endswith('-from-duration'))


def library(c, b, name, args):
    function = c.standard['duration-internal', name, len(args)]
    return c.invoke(b, function, args, active=b.record([lit(1), lit(0)]))


def pack(c, b, kind, parts, castable):
    out = b.bind(lit(0))
    if not castable:
        overflow = b.branch(eq(read(parts), lit(1)))
        overflow.bind(op('fail', c.error_number('FODT0002')))
    ok = b.branch(eq(read(parts), lit(3)))
    payload = ok.record([element(parts, lit(0)), element(parts, lit(1)), data(element(parts, lit(2)))])
    ok.set(out, box(ok, TAGS[kind], payload))
    return out


def convert(c, b, kind, item, castable):
    tag, payload = read(item), data(item)
    out = b.bind(lit(0))
    same = b.branch(eq(tag, lit(TAGS[kind])))
    same.set(out, item)
    other = same.child(node('else'))
    target = value(other, STR, c.string(kind))
    text = other.branch(either(xs_string(tag), eq(tag, lit(UNTYPED))))
    parsed = library(c, text, 'duration-parse', [target, text.vector([box(text, STR, payload)])])
    text.set(out, pack(c, text, kind, parsed, castable))
    temporal = other.branch(duration_kind(tag))
    parts = library(c, temporal, 'duration-value', [target, temporal.vector([read(payload)]),
                                                     temporal.vector([data(payload)])])
    temporal.set(out, pack(c, temporal, kind, parts, castable))
    return out


def component(c, b, name, argument):
    out = b.bind(c.empty)
    present = b.branch(read(argument))
    item = single(present, argument)
    require(present, duration_kind(read(item)))
    payload = data(item)
    pieces = [value(present, STR, c.string(name)), present.vector([read(payload)]),
              present.vector([data(payload)])]
    present.set(out, library(c, present, 'duration-part', pieces))
    return out


def equal(a, b):
    return both(eq(call('integerOrder', read(data(a)), read(data(b))), lit(1)),
                eq(call('integerOrder', data(data(a)), data(data(b))), lit(1)))
