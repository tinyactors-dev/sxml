"""Lazily index a loop-invariant string sequence on its first membership probe."""
from .ir import node, reg, lit, call, op

def index_loops(program):
    count=0
    for fn in program.findall('function'):
        for parent in list(fn.iter()):
            for loop in list(parent):
                if loop.tag!='while': continue
                changed={item.get('name') for item in loop.iter() if item.tag in ('let','set')}
                caches={}
                for block in list(loop.iter()):
                    for binding in list(block):
                        if binding.tag!='let' or len(binding)!=1: continue
                        query=binding[0]
                        if query.tag!='call' or query.get('name')!='contains_string' or query[0].tag!='register': continue
                        key=query[0].get('name')
                        if key in changed: continue
                        if key not in caches:
                            count+=1
                            caches[key]=f'index{count}'
                            parent.insert(list(parent).index(loop),node('let',lit(0),name=caches[key]))
                        name=caches[key]
                        first=node('if',op('eq',reg(name),lit(0)),
                                   node('set',call('make_index',reg(key)),name=name))
                        block.insert(list(block).index(binding),first)
                        query.set('name','indexed_string')
                        query[0]=reg(name)
    return count
