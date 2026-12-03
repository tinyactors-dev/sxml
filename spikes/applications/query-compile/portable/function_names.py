"""Generate names for reachable function items, preserving expanded names and prefixes."""
from .ir import lit, read, reg
from .semantic import ARRAY, CLOSURE, MAP, QNAME, either, eq, result, typed

FUNCTIONS='http://www.w3.org/2005/xpath-functions'
NAMESPACES={'fn':FUNCTIONS,'map':FUNCTIONS+'/map','array':FUNCTIONS+'/array',
            'math':FUNCTIONS+'/math','xs':'http://www.w3.org/2001/XMLSchema'}


def register(c):
    b=c.helper('functionName',['item'])
    item=reg('item')
    result(b.branch(either(eq(read(item),lit(MAP)),eq(read(item),lit(ARRAY)))),c.empty)
    target=b.bind(read(typed(b,item,CLOSURE)))
    rows=[(int(idx),c.fns[idx].get('uri'),c.fns[idx].get('name')) for idx in c.closures]
    rows.extend((idx,NAMESPACES[ns],name) for (ns,name,_,_),idx in c.native_refs.items()
                if ns in NAMESPACES)
    prefixes={uri:prefix for prefix,uri in NAMESPACES.items()}
    for idx,uri,local in sorted(rows):
        if not local:continue
        parts=[local,uri,prefixes.get(uri,'')]
        record=c.struct([int(c.string(part).get('value')) for part in parts])
        atom=c.atomic_constant(QNAME,int(record.get('value')))
        result(b.branch(eq(target,lit(idx))),c.constant_words([int(atom.get('value'))]))
    result(b,c.empty)
