"""Generate XPath 4.0 atomic function conversion and atomic choice coercion."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (BOOL, DEC, DOUBLE, FLOAT, INT, QNAME, STR, UNTYPED, URI, add1,
                       binary_kind, both, box, data, each, either, eq, fail, floating,
                       nonzero, require, result, vector_space, xs_string)
from .calendar_values import TAGS as CALENDAR
from .integer_types import TYPES as INTEGERS
from .string_types import TYPES as STRINGS, convert as convert_string
from .integers import numeric as integer_kind

ATOMIC={'atomic','numeric','string','integer','decimal','boolean','anyURI','untypedAtomic',
        'duration','yearMonthDuration','dayTimeDuration','qname','float','double','hexBinary','base64Binary',*INTEGERS,*STRINGS,*CALENDAR}
Z=lit(0)


def atomic(c,typ):
    if typ in ATOMIC or typ.startswith('enum-'):return True
    return typ.startswith('choice-') and all(atomic(c,n.get('type')) for n in c.unit.find(f"choice[@id='{typ}']"))


def converter(c,typ):
    name='coerceAtomic'+typ.replace('-','_')
    if c.program.find(f"function[@name='{name}']") is not None:return name
    b=c.helper(name,['state','item'])
    item=reg('item');k=read(item);v=data(item)
    result(b.branch(c.matches_type(b,item,node('type',type=typ))),item)
    if typ.startswith('choice-'):
        first=b.bind(lit(0))
        for i,member in enumerate(c.unit.find(f"choice[@id='{typ}']")):
            error=b.bind(lit(0));converted=b.bind(lit(0))
            guard=b.child(node('protect',error=error.get('name')))
            guard.set(converted,call(converter(c,member.get('type')),c.state,item))
            caught=guard.child(node('handler'));caught.set(converted,Z)
            if i==0:caught.set(first,error)
            result(b.branch(converted),converted)
        result(b,op('fail',first));return name

    # An untyped atomic value uses the normal cast rules, including their
    # lexical errors. Other source types have only the conversions below.
    raw=b.branch(eq(k,lit(UNTYPED)))
    if typ=='qname':result(raw,fail('XPTY0117'))
    elif typ.startswith('enum-'):
        string=box(raw,STR,v)
        require(raw,c.matches_type(raw,string,node('type',type=typ)));result(raw,string)
    elif typ not in ('atomic','untypedAtomic'):
        cast_as='double' if typ=='numeric' else typ
        if typ=='string':result(raw,box(raw,STR,v))
        elif cast_as not in ('float','double') or c.floats:
            cast=c.cast(node('cast',type=cast_as),raw,raw.vector([item]))
            result(raw,element(cast,Z))

    if typ in INTEGERS or typ=='integer':
        coeff=b.bind(item)
        dec=b.branch(eq(k,lit(DEC)));require(dec,op('not',data(v)));dec.set(coeff,read(v))
        require(b,integer_kind(read(coeff)))
        if typ in INTEGERS:
            tag,_,low,high=INTEGERS[typ]
            if low is not None:require(b,nonzero(call('integerOrder',coeff,c.integer_literal(low))))
            if high is not None:require(b,op('le',call('integerOrder',coeff,c.integer_literal(high)),lit(1)))
            result(b,b.record([read(coeff),data(coeff),lit(tag)]))
        else:result(b,coeff)
        return name

    if typ in STRINGS:
        text=b.branch(xs_string(k));converted=convert_string(text,typ,v)
        require(text,both(converted,call('string_eq',data(converted),v)))
        result(text,converted)
    elif typ=='string' or typ.startswith('enum-'):
        uri=b.branch(eq(k,lit(URI)));converted=box(uri,STR,v)
        require(uri,c.matches_type(uri,converted,node('type',type=typ)));result(uri,converted)
    elif typ in ('dayTimeDuration','yearMonthDuration'):
        from .durations import TAGS as durations, duration_kind
        temporal=b.branch(duration_kind(k))
        absent=read(v) if typ=='dayTimeDuration' else data(v)
        require(temporal,eq(call('integerOrder',absent,c.integer_literal(0)),lit(1)))
        # The value is unchanged. Zero has a subtype-specific canonical lexical form.
        converted=c.cast(node('cast',type=typ),temporal,temporal.vector([item]))
        result(temporal,element(converted,Z))
    elif typ=='dateTimeStamp':
        from .calendar_values import TAGS as calendars, has_zone
        date=b.branch(eq(k,lit(calendars['dateTime'])))
        require(date,has_zone(c,item))
        result(date,box(date,calendars['dateTimeStamp'],v))
    elif typ in ('hexBinary','base64Binary'):
        from .semantic import TAGS
        binary=b.branch(binary_kind(k));result(binary,box(binary,TAGS[typ],v))
    elif typ in ('decimal','double','float') and c.floats:
        from .decimals import number_kind
        num=b.branch(floating(k) if typ=='decimal' else number_kind(k))
        if typ=='decimal':
            require(num,op('lt',op('fp-calc',Z,lit(9),v,Z),lit(2)),'FOCA0002')
            result(num,call('floatDecimal',item,lit(1)))
        else:result(num,call('toFloating',lit(FLOAT if typ=='float' else DOUBLE),item))
    elif typ=='anyURI':
        text=b.branch(xs_string(k));result(text,box(text,URI,call('normalize',v)))
    result(b,fail('XPTY0004'));return name


def sequence(c,b,s,typ):
    seq=b.bind(call('atomizeSeq',s))
    if typ=='atomic':return seq
    # Most function arguments already match. Preserve the vector in that case.
    out=b.bind(seq);changed=b.bind(Z)
    def visit(bb,item,i):
        converted=bb.bind(call(converter(c,typ),c.state,item))
        first=bb.branch(both(op('not',changed),op('ne',converted,item)))
        first.set(out,vector_space(first,read(seq)))
        first.loop(i,lambda cc,j:cc.write(out,add1(j),element(seq,j)))
        first.set(changed,lit(1))
        bb.branch(changed).write(out,add1(i),converted)
    each(b,seq,visit)
    return out
