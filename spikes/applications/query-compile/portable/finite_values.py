"""Propagate finite scalar alternatives to operations with binding-time parameters."""
from .ir import element,lit,node,op,read
from .semantic import both,eq
from .static_strings import known


def members(c,operand):
    if operand in c.alternatives:return c.alternatives[operand]
    items=known(c,operand)
    if items is None or len(items)>1:return None
    if len(items) and items[0].tag not in ('string','anyURI','untypedAtomic','hexBinary','base64Binary','integer','boolean','qname'):
        return None
    return (int(operand.get('value')),)


def join(c,out,*operands):
    choices=set()
    for arg in operands:
        values=members(c,arg)
        if values is None:return
        choices.update(values)
    c.alternatives[out]=tuple(sorted(choices))


def split(c,n,env,b):
    from .static_parameters import CONFIGURATION
    positions=(c.static_parameters.get(n.get('function'),()) if 'function' in n.attrib else
               CONFIGURATION.get((n.get('namespace'),n.get('builtin')),()))
    for i in positions:
        if i>=len(n) or n[i].tag!='slot':continue
        slot=n[i].get('id')
        choices=c.alternatives.get(env.get(slot))
        if not choices:continue
        arg=c.atom(n[i],env,b)
        out=b.bind(c.empty)
        block=b
        for pos,pointer in enumerate(choices):
            fixed=lit(pointer)
            if pos+1<len(choices):
                # Conditionals and filters preserve the original atomic item
                # handle, including its precise type and IEEE representation.
                match=(op('not',read(arg)) if pointer==int(c.empty.get('value')) else
                       both(read(arg),eq(element(arg,lit(0)),element(fixed,lit(0)))))
                branch=block.branch(match)
            else:branch=block
            local=dict(env);local[slot]=fixed
            branch.set(out,c.instruction(n,local,branch))
            if branch is not block:block=branch.child(node('else'))
        return out
    return None
