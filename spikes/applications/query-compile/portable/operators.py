"""Resolve a statically named fn:op to the same lowering used by infix expressions."""
from .ir import call, lit, op, read
from .semantic import (BOOL, CLOSURE, append, both, builder, either, fail, finish,
                       value)

OPERATORS = {',':'sequence', 'and':'and', 'or':'or', '+':'add', '-':'subtract',
             '*':'multiply', 'div':'divide', 'idiv':'integer_divide', 'mod':'modulo',
             '||':'concatenate', '|':'union', '<<':'precedes', '>>':'follows',
             'to':'range', 'otherwise':'otherwise'}
for spelling in ('is','is-not','precedes','follows','precedes-or-is','follows-or-is',
                 'union','intersect','except'):
    OPERATORS[spelling]=spelling.replace('-','_')
for symbol,word,relation in [('=','eq','equal'),('!=','ne','not_equal'),
                             ('<','lt','less'),('<=','le','less_or_equal'),
                             ('>','gt','greater'),('>=','ge','greater_or_equal')]:
    OPERATORS[symbol]='general_'+relation
    OPERATORS[word]='value_'+relation


def reference(c,b,spelling,default):
    if spelling=='but with':
        raise ValueError('fn:op("but with") requires XDM record update')
    operation=OPERATORS.get(spelling)
    if operation is None:return b.bind(fail('XPTY0004'))
    key=('operator',operation,2,default)
    target=c.native_refs.setdefault(key,len(c.fns)+1+len(c.native_refs))
    c.native_types[key]=c.unit.find('operator-type').get('type')
    return value(b,CLOSURE,c.struct([target]))


def invoke(c,b,operation,args,default):
    left,right=args
    if operation=='sequence':
        out=builder(b);append(b,out,left);append(b,out,right)
        return finish(b,out)
    if operation=='otherwise':
        out=b.bind(left);b.branch(op('not',read(left))).set(out,right)
        return out
    if operation in ('and','or'):
        first=b.bind(c.truth(b,left));second=b.bind(c.truth(b,right))
        return value(b,BOOL,(both if operation=='and' else either)(first,second))
    if operation=='concatenate':
        left=b.bind(call('atomizeSeq',left));right=b.bind(call('atomizeSeq',right))
    return c.binary(operation,b,left,right,default)
