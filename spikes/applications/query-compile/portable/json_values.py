"""Generate the default fn:parse-json reader over Unicode scalars and an explicit stack."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ARRAY, BOOL, DOUBLE, MAP, STR, add1, both, box, builder, data, each,
                       either, eq, fail, field, finish, push, require, result, value)

ZERO,ONE,END=lit(0),lit(1),lit(0xffffffff)


def between(x,low,high):
    return both(op('ge',x,lit(low)),op('le',x,lit(high)))


def syntax(b,condition):
    require(b,condition,'FOJS0001')


def register(c):
    if c.program.find("function[@name='jsonRead']") is not None:return
    from .map_index import register as map_index
    map_index(c)

    def peek(p):return call('jsonPeek',p)
    def advance(b,p,n=ONE):b.write(p,ONE,op('add',data(p),n))
    def take(b,p):
        ch=b.bind(peek(p));syntax(b,op('ne',ch,END));advance(b,p);return ch
    def consume(b,p,char):
        syntax(b,eq(peek(p),lit(ord(char))));advance(b,p)
    def space(b,p):b.bind(call('jsonSpace',p))

    b=c.helper('jsonPeek',['p']);p=reg('p');s=read(p);i=data(p)
    result(b.branch(op('ge',i,read(s))),END);result(b,element(s,i))
    b=c.helper('jsonSpace',['p']);loop=b.child(node('while',ONE));ch=loop.bind(peek(p))
    ws=either(eq(ch,lit(32)),either(eq(ch,lit(13)),between(ch,9,10)))
    loop.branch(op('not',ws)).body.append(node('break'));advance(loop,p);result(b,ZERO)

    b=c.helper('jsonHex4',['p']);word=b.bind(ZERO)
    def nibble(bb,i):
        ch=take(bb,p);digit=bb.bind(lit(16))
        for lo,hi,base in [(48,57,48),(65,70,55),(97,102,87)]:
            hit=bb.branch(between(ch,lo,hi));hit.set(digit,op('sub',ch,lit(base)))
        syntax(bb,op('lt',digit,lit(16)));bb.set(word,op('add',op('mul',word,lit(16)),digit))
    b.loop(lit(4),nibble);result(b,word)

    b=c.helper('jsonString',['p']);consume(b,p,'"');buf=builder(b)
    loop=b.child(node('while',ONE));ch=take(loop,p)
    loop.branch(eq(ch,lit(34))).body.append(node('break'))
    syntax(loop,op('ge',ch,lit(32)))
    esc=loop.branch(eq(ch,lit(92)));code=take(esc,p)
    unicode=esc.branch(eq(code,lit(117)));unicode.set(ch,call('jsonHex4',p))
    high=unicode.branch(between(ch,0xd800,0xdbff))
    pair=high.branch(call('slice_eq',read(p),data(p),c.string(r'\u')))
    start=pair.bind(data(p));advance(pair,p,lit(2));low=pair.bind(call('jsonHex4',p))
    valid=pair.branch(between(low,0xdc00,0xdfff))
    valid.set(ch,op('add',lit(65536),op('add',op('mul',op('sub',ch,lit(0xd800)),lit(1024)),op('sub',low,lit(0xdc00)))))
    pair_else=valid.child(node('else'));pair_else.write(p,ONE,start)
    unicode.branch(either(eq(ch,ZERO),either(between(ch,0xd800,0xdfff),between(ch,0xfffe,0xffff)))).set(ch,lit(0xfffd))
    short=unicode.child(node('else'));short.set(ch,END)
    for symbol,number in [('"',34),('\\',92),('/',47),('b',8),('f',12),('n',10),('r',13),('t',9)]:
        short.branch(eq(code,lit(ord(symbol)))).set(ch,lit(number))
    syntax(short,op('ne',ch,END));push(loop,buf,ch)
    result(b,finish(b,buf))

    b=c.helper('jsonDigits',['p']);first=b.bind(data(p))
    loop=b.child(node('while',between(peek(p),48,57)));advance(loop,p)
    syntax(b,op('gt',data(p),first));result(b,ZERO)
    b=c.helper('jsonNumber',['p']);start=b.bind(data(p))
    advance(b.branch(eq(peek(p),lit(45))),p)
    zero=b.branch(eq(peek(p),lit(48)));advance(zero,p)
    more=zero.child(node('else'));more.bind(call('jsonDigits',p))
    frac=b.branch(eq(peek(p),lit(46)));advance(frac,p);frac.bind(call('jsonDigits',p))
    mark=b.bind(peek(p));exp=b.branch(either(eq(mark,lit(69)),eq(mark,lit(101))))
    advance(exp,p);sign=exp.bind(peek(p));advance(exp.branch(either(eq(sign,lit(45)),eq(sign,lit(43)))),p)
    exp.bind(call('jsonDigits',p))
    lexical=b.bind(call('slice',read(p),start,op('sub',data(p),start)))
    bits=b.bind(op('fp-parse',ZERO,lexical));syntax(b,bits);result(b,value(b,DOUBLE,bits))

    b=c.helper('jsonRead',['text']);text=reg('text');p=b.record([text,ZERO])
    advance(b.branch(eq(peek(p),lit(0xfeff))),p)
    frame=b.bind(ZERO);parsed=b.bind(c.empty)
    # state 0 expects a value, 1 an object key and 2 a completed value.
    state=b.bind(ZERO);loop=b.child(node('while',ONE));space(loop,p)
    key=loop.branch(eq(state,ONE));key.write(frame,lit(4),box(key,STR,key.bind(call('jsonString',p))))
    space(key,p);consume(key,p,':');key.set(state,ZERO);space(key,p)
    item=loop.branch(eq(state,ZERO));ch=item.bind(peek(p))
    container=item.branch(either(eq(ch,lit(91)),eq(ch,lit(123))))
    advance(container,p);object_flag=container.bind(eq(ch,lit(123)));members=builder(container)
    index=container.bind(ZERO);obj=container.branch(object_flag);obj.set(index,obj.record([ZERO,ZERO,ZERO]))
    container.set(frame,container.record([frame,object_flag,members,index,ZERO]))
    space(container,p);next_ch=container.bind(peek(p))
    empty=container.branch(either(both(object_flag,eq(next_ch,lit(125))),
                                  both(op('not',object_flag),eq(next_ch,lit(93)))))
    advance(empty,p);empty.set(parsed,empty.vector([empty.record([op('add',lit(ARRAY),object_flag),c.empty])]))
    empty.set(frame,read(frame));empty.set(state,lit(2))
    filled=empty.child(node('else'));filled.set(state,object_flag);filled.body.append(node('continue'))
    leaf=container.child(node('else'))
    string=leaf.branch(eq(ch,lit(34)));string.set(parsed,value(string,STR,string.bind(call('jsonString',p))))
    other=string.child(node('else'))
    for spelling,constant in [('true',1),('false',0),('null',None)]:
        literal=other.branch(eq(ch,lit(ord(spelling[0]))))
        syntax(literal,call('slice_eq',text,data(p),c.string(spelling)));advance(literal,p,lit(len(spelling)))
        literal.set(parsed,c.empty if constant is None else value(literal,BOOL,lit(constant)))
        other=literal.child(node('else'))
    other.set(parsed,call('jsonNumber',p));leaf.set(state,lit(2))

    # Attach a completed value, then close, continue, or return the root.
    space(loop,p);root=loop.branch(op('not',frame));syntax(root,eq(peek(p),END));result(root,parsed)
    object_flag=loop.bind(data(frame));members=loop.bind(field(frame,2))
    obj=loop.branch(object_flag);key=obj.bind(field(frame,4))
    slot=obj.bind(call('mapAssemblySlot',field(frame,3),members,key))
    fresh=obj.branch(op('not',read(slot)));entry=fresh.record([key,parsed]);push(fresh,members,entry);fresh.write(slot,ZERO,entry)
    push(obj.child(node('else')),members,parsed)
    end=take(loop,p);comma=loop.branch(eq(end,lit(44)));comma.set(state,object_flag);comma.body.append(node('continue'))
    syntax(loop,either(both(object_flag,eq(end,lit(125))),both(op('not',object_flag),eq(end,lit(93)))))
    table=finish(loop,members);loop.set(parsed,loop.vector([loop.record([op('add',lit(ARRAY),object_flag),table])]))
    loop.set(frame,read(frame));loop.set(state,lit(2))
    result(b,fail('FOJS0001'))
