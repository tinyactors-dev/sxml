"""Binary search the packed run tables exported by the SXML Unicode database."""
from .ir import element, lit, node, op, read
from .semantic import result


def lookup(b, table, scalar):
    low = b.bind(lit(0))
    high = b.bind(read(table))
    more = b.child(node('while', op('gt', op('sub', high, low), lit(1))))
    mid = more.bind(op('add', low, op('div', op('sub', high, low), lit(2))))
    following = more.branch(op('le', op('div', element(table, mid), lit(256)), scalar))
    following.set(low, mid)
    following.child(node('else')).set(high, mid)
    result(b, op('mod', element(table, low), lit(256)))
