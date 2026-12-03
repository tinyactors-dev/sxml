"""Generate an evaluation-local open-addressed index for map construction."""
from .ir import call, lit, node, op, read, reg
from .semantic import (INT, add1, both, data, each, either, eq, field, result,
                       string_kind, vector_space)

ZERO=lit(0)
ONE=lit(1)


def register(c):
    if c.program.find("function[@name='mapAssemblySlot']") is not None:return

    b=c.helper('mapProbe',['table','key'])
    table,key=reg('table'),reg('key')
    hashed=b.bind(data(key))
    text=b.branch(string_kind(read(key)));text.set(hashed,ZERO)
    each(text,data(key),lambda bb,ch,i:bb.set(hashed,op('wrap-add',op('wrap-mul',hashed,lit(31)),ch)))
    index=b.bind(op('mod',hashed,read(table)))
    probe=b.child(node('while',ONE))
    slot=probe.bind(op('add',table,add1(index)));entry=probe.bind(read(slot))
    result(probe.branch(op('not',entry)),slot)
    result(probe.branch(call('sameAtomic',read(entry),key,ZERO)),slot)
    probe.set(index,op('mod',add1(index),read(table)))
    result(b,ZERO)

    # State holds a scratch slot, the active table and a permanent fallback flag.
    b=c.helper('mapAssemblySlot',['state','entries','key'])
    state,entries,key=reg('state'),reg('entries'),reg('key')
    eligible=either(eq(read(key),lit(INT)),string_kind(read(key)))
    b.branch(op('not',eligible)).write(state,lit(2),ONE)
    indexed=b.branch(both(op('not',field(state,2)),op('ge',read(entries),lit(8))))
    table=indexed.bind(data(state));grow=indexed.bind(op('not',table))
    old=indexed.branch(table)
    old.set(grow,op('ge',read(entries),op('div',read(table),lit(2))))
    resize=indexed.branch(grow);size=resize.bind(lit(32))
    larger=resize.branch(table);larger.set(size,op('mul',read(table),lit(2)))
    resize.set(table,vector_space(resize,size))
    resize.loop(size,lambda bb,i:bb.write(table,add1(i),ZERO))
    cursor=resize.bind(data(entries))
    copy=resize.child(node('while',cursor));pair=copy.bind(read(cursor))
    copy.write(copy.bind(call('mapProbe',table,read(pair))),ZERO,pair)
    copy.set(cursor,data(cursor));resize.write(state,ONE,table)
    result(indexed,call('mapProbe',table,key))

    # Mixed numeric kinds (including NaN and decimal) need XDM same-key.
    # The insertion-order list is authoritative both before and after indexing.
    cursor=b.bind(data(entries));scan=b.child(node('while',cursor))
    result(scan.branch(call('sameAtomic',read(read(cursor)),key,ZERO)),cursor)
    scan.set(cursor,data(cursor));b.write(state,ZERO,ZERO);result(b,state)
