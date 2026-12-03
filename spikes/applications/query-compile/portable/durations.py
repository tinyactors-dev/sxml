"""Bridge duration values to the compiler's ordinary XQuery duration module."""
from .ir import call, element, lit, node, op, read
from .semantic import BOOL, INT, STR, UNTYPED, both, box, data, either, eq, field, require, single, value, xs_string

TAGS = {'duration':28, 'yearMonthDuration':29, 'dayTimeDuration':30}
PARTS = {'years', 'months', 'days', 'hours', 'minutes', 'seconds'}


def duration_kind(k):
    return both(op('ge', k, lit(28)), op('le', k, lit(30)))


def needed(n):
    name = n.get('builtin', n.get('name', ''))
    return (n.tag in TAGS or n.get('type') in TAGS or n.get('namespace') == 'xs' and name in TAGS
            or n.get('namespace') == 'fn' and (name.endswith('-from-duration') or name in ('implicit-timezone','seconds','duration-to-seconds')))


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
    tag = lit(TAGS[kind]) if isinstance(kind,str) else kind
    ok.set(out, ok.record([tag, payload]))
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

def arithmetic(c, b, name, a, other):
    """Dispatch the temporal entries of the XPath binary operator table."""
    from .decimals import number_kind
    from .semantic import floating, result
    kind, right = read(a), read(other)
    if name in ('add','subtract','divide'):
        pair = b.branch(both(duration_kind(kind), duration_kind(right)))
        require(pair, both(eq(kind,right),op('ne',kind,lit(TAGS['duration']))))
        am, an, bm, bn = read(data(a)), data(data(a)), read(data(other)), data(data(other))
        if name == 'divide':
            left = pair.bind(an)
            divisor = pair.bind(bn)
            months = pair.branch(eq(kind,lit(TAGS['yearMonthDuration'])))
            months.set(left,am)
            months.set(divisor,bm)
            result(pair,call('numberOp',lit(5),left,divisor))
        else:
            opcode = lit(0 if name == 'add' else 1)
            m = pair.bind(call('integerOp',opcode,am,bm))
            n = pair.bind(call('integerOp',opcode,an,bn))
            family = family_name(c,pair,kind)
            normalized = library(c,pair,'duration-value',[family,pair.vector([m]),pair.vector([n])])
            result(pair,pack(c,pair,kind,normalized,False))
    if name in ('multiply','divide'):
        temporal, factor = b.bind(a), b.bind(other)
        if name == 'multiply':
            swap = b.branch(duration_kind(right))
            swap.set(temporal,other)
            swap.set(factor,a)
        tag = b.bind(read(temporal))
        require(b,both(duration_kind(tag),number_kind(read(factor))))
        family = family_name(c,b,tag)
        if c.floats:
            fp = b.branch(floating(read(factor)))
            classification = fp.bind(op('fp-calc',lit(0),lit(9),data(factor),lit(0)))
            fp.branch(eq(classification,lit(3))).bind(op('fail',c.error_number('FOCA0005')))
            infinite = fp.branch(eq(classification,lit(2)))
            if name == 'multiply':
                infinite.bind(op('fail',c.error_number('FODT0002')))
            else:
                zero = value(infinite,INT,lit(0))
                parts = library(c,infinite,'duration-value',[family,zero,zero])
                result(infinite,pack(c,infinite,tag,parts,False))
        numeric = c.cast(node('cast',type='decimal'),b,b.vector([factor]))
        args = [family,b.vector([read(data(temporal))]),b.vector([data(data(temporal))]),
                numeric,value(b,BOOL,lit(int(name=='divide')))]
        normalized = library(c,b,'duration-scale',args)
        return pack(c,b,tag,normalized,False)
    return op('fail',c.error_number('XPTY0004'))


def family_name(c,b,kind):
    name=b.bind(c.string('duration'))
    for subtype in ('yearMonthDuration','dayTimeDuration'):
        b.branch(eq(kind,lit(TAGS[subtype]))).set(name,c.string(subtype))
    return value(b,STR,name)

def arithmetic_operation(c,b,name,left,right):
    return c.operation(b,('duration-arithmetic',name),[left,right],
                       lambda block,x,y:arithmetic(c,block,name,x,y))

def seconds(c,b,name,arg):
    if name=='implicit-timezone':
        zero=value(b,INT,lit(0))
        parts=library(c,b,'duration-value',[value(b,STR,c.string('dayTimeDuration')),zero,zero])
        return b.vector([pack(c,b,'dayTimeDuration',parts,False)])
    out=b.bind(c.empty)
    given=b.branch(read(arg))
    item=single(given,arg)
    if name=='duration-to-seconds':
        require(given,eq(read(item),lit(TAGS['dayTimeDuration'])))
        # Multiplication by a fixed-point reciprocal preserves every nanosecond.
        given.set(out,library(c,given,'duration-seconds',[given.vector([data(data(item))])]))
    else:
        ticks=library(c,given,'seconds-nanos',[given.vector([item])])
        parts=library(c,given,'duration-value',[value(given,STR,c.string('dayTimeDuration')),value(given,INT,lit(0)),ticks])
        given.set(out,given.vector([pack(c,given,'dayTimeDuration',parts,False)]))
    return out
