"""Connect the XDM calendar primitives to the ordinary XQuery calendar module."""
from .ir import call, element, lit, node, op, read
from .semantic import (INT, STR, UNTYPED, both, box, data, either, eq, field,
                       require, result, single, value, xs_string)

TAGS = dict(zip(('dateTime', 'dateTimeStamp', 'date', 'time', 'gYearMonth',
                 'gYear', 'gMonthDay', 'gDay', 'gMonth'), range(31, 40)))
DATE_PARTS = ('year', 'month', 'day')
TIME_PARTS = ('hours', 'minutes', 'seconds')
COMPONENTS = {part+'-from-'+kind: (kind,part) for kind,parts in (
    ('dateTime', (*DATE_PARTS, *TIME_PARTS)), ('date', DATE_PARTS), ('time', TIME_PARTS))
    for part in (*parts, 'timezone')}
ADJUST = {'adjust-'+kind+'-to-timezone': kind for kind in ('dateTime','date','time')}
NO_ZONE = 1000


def needed(n):
    from .evaluation_clock import CURRENT
    name = n.get('builtin', n.get('name'))
    return (n.tag == 'calendar' or n.get('type') in TAGS or n.get('namespace') == 'xs' and name in TAGS
            or n.get('namespace') == 'fn' and (name in COMPONENTS or name in ADJUST or name in CURRENT or name in ('dateTime','days-in-month','unix-dateTime')))


def calendar_kind(k):
    return both(op('ge',k,lit(TAGS['dateTime'])), op('le',k,lit(TAGS['gMonth'])))


def datetime_kind(k):
    return either(eq(k,lit(TAGS['dateTime'])),eq(k,lit(TAGS['dateTimeStamp'])))


def compatible(a,b):
    return either(eq(a,b),both(datetime_kind(a),datetime_kind(b)))


def has_zone(c,item):
    return op('ne',call('integerOrder',field(data(item),4),c.integer_literal(NO_ZONE)),lit(1))


def constant(c,x):
    kind = x.get('type')
    y,m,d,t,z = (int(x.get(s)) for s in ('year','month','day','ticks','zone'))
    if not m: m = 12 if kind in ('time','gDay') else 1
    if not d: d = 31 if kind == 'time' else 1
    if kind in ('time','gDay','gMonth','gMonthDay'): y = 1972
    march_y = y - int(m < 3)
    march_m = m + 9 if m < 3 else m - 3
    day = 365*march_y + march_y//4 - march_y//100 + march_y//400 + (153*march_m+2)//5 + d-1
    key = day*86400000000000 + t - (0 if z == NO_ZONE else z*60000000000)
    fields = [int(c.integer_literal(v).get('value')) for v in (y,m,d,t,z,key)]
    fields.append(int(c.string(x.get('text')).get('value')))
    return TAGS[kind], int(c.struct(fields).get('value'))


def library(c,b,name,args):
    target = c.standard['calendar-internal',name,len(args)]
    return c.invoke(b,target,args,active=b.record([lit(1),lit(0)]))


def pack(c,b,kind,parts,castable=False):
    out = b.bind(lit(0))
    if not castable:
        b.branch(eq(read(parts),lit(1))).bind(op('fail',c.error_number('FODT0001')))
    good = b.branch(eq(read(parts),lit(7)))
    fields = [element(parts,lit(i)) for i in range(6)] + [data(element(parts,lit(6)))]
    tag = lit(TAGS[kind]) if isinstance(kind,str) else kind
    good.set(out,good.record([tag,good.record(fields)]))
    return out


def project(c,b,kind,fields):
    args = [value(b,STR,c.string(kind)),*(b.vector([v]) for v in fields)]
    return pack(c,b,kind,library(c,b,'calendar-value',args))


def convert(c,b,kind,item,castable):
    k,v = read(item),data(item)
    result(b.branch(eq(k,lit(TAGS[kind]))),item)
    text = b.branch(either(xs_string(k),eq(k,lit(UNTYPED))))
    args = [value(text,STR,c.string(kind)),value(text,STR,v)]
    result(text,pack(c,text,kind,library(c,text,'calendar-parse',args),castable))
    permitted = datetime_kind(k)
    if kind != 'time':
        permitted = either(permitted,eq(k,lit(TAGS['date'])))
    source = b.branch(permitted)
    if kind == 'dateTimeStamp':
        absent = source.branch(op('not',has_zone(c,item)))
        result(absent,lit(0) if castable else op('fail',c.error_number('FORG0001')))
    result(source,project(c,source,kind,[field(v,i) for i in range(5)]))
    return lit(0)


def general_operand(c,b,item,other_tag):
    # General comparisons convert untypedAtomic to the primitive type of the other operand.
    target = b.bind(other_tag)
    b.branch(eq(target,lit(TAGS['dateTimeStamp']))).set(target,lit(TAGS['dateTime']))
    name = b.bind(c.string('dateTime'))
    for kind,tag in TAGS.items():
        if kind not in ('dateTime','dateTimeStamp'):
            b.branch(eq(target,lit(tag))).set(name,c.string(kind))
    parts = library(c,b,'calendar-parse',[value(b,STR,name),value(b,STR,data(item))])
    parsed = pack(c,b,target,parts)
    require(b,parsed,'FORG0001')
    return parsed


def month_length(c,b,arg):
    out = b.bind(c.empty)
    given = b.branch(read(arg))
    item = single(given,arg)
    k = read(item)
    require(given,either(datetime_kind(k),either(eq(k,lit(TAGS['date'])),eq(k,lit(TAGS['gYearMonth'])))))
    v = data(item)
    given.set(out,library(c,given,'days',[given.vector([read(v)]),given.vector([data(v)])]))
    return out


def component(c,b,name,arg):
    kind,part = COMPONENTS[name]
    out = b.bind(c.empty)
    given = b.branch(read(arg))
    item = single(given,arg)
    tag = read(item)
    if kind=='dateTime':
        require(given,calendar_kind(tag))
        if part!='timezone':
            families = {'year': ('date','gYearMonth','gYear'), 'month': ('date','gYearMonth','gMonth','gMonthDay'),
                        'day': ('date','gMonthDay','gDay')}
            present = datetime_kind(tag)
            for typ in families.get(part,('time',)):
                present = either(present,eq(tag,lit(TAGS[typ])))
            given = given.branch(present)
    else:
        require(given,eq(tag,lit(TAGS[kind])))
    v = data(item)
    if part in DATE_PARTS:
        given.set(out,given.vector([field(v,DATE_PARTS.index(part))]))
    elif part == 'timezone':
        from .durations import library as duration_library, pack as duration_pack
        zoned = given.branch(has_zone(c,item))
        ticks = zoned.bind(call('integerOp',lit(2),field(v,4),c.integer_literal(60000000000)))
        args = [value(zoned,STR,c.string('dayTimeDuration')),value(zoned,INT,lit(0)),zoned.vector([ticks])]
        duration = duration_pack(c,zoned,'dayTimeDuration',duration_library(c,zoned,'duration-value',args),False)
        zoned.set(out,zoned.vector([duration]))
    else:
        given.set(out,library(c,given,'clock-part',[value(given,STR,c.string(part)),given.vector([field(v,3)])]))
    return out


def combine(c,b,left,right):
    out = b.bind(c.empty)
    given = b.branch(both(read(left),read(right)))
    date,time = single(given,left),single(given,right)
    require(given,both(eq(read(date),lit(TAGS['date'])),eq(read(time),lit(TAGS['time']))))
    v,w = data(date),data(time)
    zone = given.bind(field(v,4))
    both_zoned = given.branch(both(has_zone(c,date),has_zone(c,time)))
    different = both_zoned.branch(op('ne',call('integerOrder',zone,field(w,4)),lit(1)))
    different.bind(op('fail',c.error_number('FORG0008')))
    given.branch(op('not',has_zone(c,date))).set(zone,field(w,4))
    item = project(c,given,'dateTime',[read(v),data(v),field(v,2),field(w,3),zone])
    given.set(out,given.vector([item]))
    return out


def adjust(c,b,kind,args):
    out = b.bind(c.empty)
    given = b.branch(read(args[0]))
    item = single(given,args[0])
    require(given,compatible(read(item),lit(TAGS[kind])))
    zone = given.bind(c.integer_literal(0 if len(args)==1 else NO_ZONE))
    if len(args)==2:
        from .durations import TAGS as durations
        explicit = given.branch(read(args[1]))
        offset = single(explicit,args[1])
        require(explicit,eq(read(offset),lit(durations['dayTimeDuration'])))
        ticks = data(data(offset))
        minute = c.integer_literal(60000000000)
        explicit.set(zone,call('integerOp',lit(3),ticks,minute))
        remainder = explicit.bind(call('integerOp',lit(4),ticks,minute))
        in_range = both(op('le',call('integerOrder',zone,c.integer_literal(840)),lit(1)),
                        op('ge',call('integerOrder',zone,c.integer_literal(-840)),lit(1)))
        invalid = explicit.branch(op('not',both(in_range,eq(read(remainder),lit(INT)))))
        invalid.bind(op('fail',c.error_number('FODT0003')))
        explicit.branch(data(remainder)).bind(op('fail',c.error_number('FODT0003')))
    v = data(item)
    parts = library(c,given,'adjust-zone',[value(given,STR,c.string(kind)),given.vector([field(v,5)]),
                                           given.vector([field(v,4)]),given.vector([zone])])
    given.set(out,given.vector([pack(c,given,kind,parts)]))
    return out


def arithmetic(c,b,name,left,right):
    from .durations import TAGS as durations, library as dur_library, pack as dur_pack
    a,d = b.bind(left),b.bind(right)
    if name=='add':
        swap = b.branch(calendar_kind(read(d)))
        swap.set(a,right)
        swap.set(d,left)
    k = b.bind(read(a))
    require(b,both(op('ge',k,lit(TAGS['dateTime'])),op('le',k,lit(TAGS['time']))))
    if name=='subtract':
        pair = b.branch(calendar_kind(read(d)))
        require(pair,compatible(k,read(d)))
        delta = pair.bind(call('integerOp',lit(1),field(data(a),5),field(data(d),5)))
        args = [value(pair,STR,c.string('dayTimeDuration')),value(pair,INT,lit(0)),pair.vector([delta])]
        result(pair,dur_pack(c,pair,'dayTimeDuration',dur_library(c,pair,'duration-value',args),False))
    is_dt = eq(read(d),lit(durations['dayTimeDuration']))
    is_ym = both(eq(read(d),lit(durations['yearMonthDuration'])),op('ne',k,lit(TAGS['time'])))
    require(b,either(is_dt,is_ym))
    months,nanos = read(data(d)),data(data(d))
    if name=='subtract':
        zero = c.integer_literal(0)
        months = b.bind(call('integerOp',lit(1),zero,months))
        nanos = b.bind(call('integerOp',lit(1),zero,nanos))
    tag = b.bind(k)
    b.branch(eq(k,lit(TAGS['dateTimeStamp']))).set(tag,lit(TAGS['dateTime']))
    kind = b.bind(c.string('dateTime'))
    for typ in ('date','time'):
        b.branch(eq(tag,lit(TAGS[typ]))).set(kind,c.string(typ))
    args = [value(b,STR,kind), *(b.vector([field(data(a),i)]) for i in range(5)),
            b.vector([months]),b.vector([nanos])]
    return pack(c,b,tag,library(c,b,'calendar-shift',args))
