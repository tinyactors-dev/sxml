"""Generate fn:char using SXML's HTML character reference names and XML 1.1 repertoire."""
from pathlib import Path
import subprocess
from .ir import call, element, lit, node, op, read, reg
from .semantic import INT, STR, add1, both, data, either, eq, fail, require, result, single, value, xs_string


RANGES = ((1, 0xd7ff), (0xe000, 0xfffd), (0x10000, 0x10ffff))


def permitted(ch):
    def between(a,z):return both(op('ge',ch,lit(a)),op('le',ch,lit(z)))
    first, second, third = (between(a,z) for a,z in RANGES)
    return either(first,either(second,third))


def character(c,b,seq):
    if c.program.find("function[@name='characterReference']") is None:
        frontend=Path(__file__).resolve().parents[1]/'build/frontend'
        rows=subprocess.check_output([frontend,'--character-reference-data'],text=True).splitlines()
        names={chr(92)+k:v for k,v in zip('nrtbf','\n\r\t\b\f')}
        for row in rows:
            key,*points=row.split()
            names[key]=''.join(chr(int(cp)) for cp in points)
        offsets=[]
        for key,text in sorted(names.items()):
            offsets.extend(int(c.string(s).get('value')) for s in (key,text))
        table=c.constant_words(offsets)
        fn=c.helper('characterReference',['key'])
        key=reg('key');low=fn.bind(lit(0));high=fn.bind(lit(len(names)))
        search=fn.child(node('while',op('lt',low,high)))
        mid=search.bind(op('add',low,op('div',op('sub',high,low),lit(2))))
        i=search.bind(op('mul',mid,lit(2)));order=search.bind(call('strCompare',element(table,i),key))
        result(search.branch(eq(order,lit(1))),element(table,add1(i)))
        less=search.branch(eq(order,lit(0)));less.set(low,add1(mid))
        less.child(node('else')).set(high,mid)
        result(fn,fail('FOCH0005'))
    item=single(b,seq);k=read(item);v=data(item);text=b.bind(c.empty_string)
    named=b.branch(xs_string(k));named.set(text,call('characterReference',v))
    number=named.child(node('else'));require(number,eq(k,lit(INT)),'FOCH0005')
    require(number,permitted(v),'FOCH0005');number.set(text,number.vector([v]))
    return value(b,STR,text)
