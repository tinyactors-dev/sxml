"""Generate fn:parse-json readers over Unicode scalars and an explicit stack."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (ARRAY, BOOL, DOUBLE, MAP, QNAME, STR, append, both, box, builder, collection_box, data, each,
                       either, eq, fail, field, finish, push, require, result, single, string_kind, typed, value)

ZERO,ONE,END=lit(0),lit(1),lit(0xffffffff)


def between(x,low,high):
    return both(op('ge',x,lit(low)),op('le',x,lit(high)))


def syntax(b,condition):
    require(b,condition,'FOJS0001')


# The options record stores the duplicate mode, number format, escape flag,
# null sequence, and optional unary replacement function.
DUPLICATES, NUMBER_FORMAT, ESCAPE, NULL, FALLBACK = range(5)


def options(c,b,s,xml=False):
    config=b.record([END if xml else ZERO,ZERO,ZERO,c.empty,ZERO,ZERO])
    policies=('use-first','retain' if xml else 'use-last','reject')
    rules=[('duplicates','string',DUPLICATES,policies),('escape','boolean',ESCAPE,None),
           ('liberal','boolean',None,None),('fallback','function',FALLBACK,None)]
    if xml:rules.append(('validate','boolean',5,None))
    else:rules.extend([('number-format','string',NUMBER_FORMAT,('double','decimal','adaptive')),
                       ('null','item',NULL,None)])
    supplied=b.branch(read(s));table=typed(supplied,single(supplied,s),MAP)

    def decode(bb,entry,_):
        key=read(entry);kind=bb.bind(read(key));seq=bb.bind(data(entry))
        extension=bb.branch(eq(kind,lit(QNAME)))
        require(extension,read(data(data(key))))
        bb=extension.child(node('else'))
        require(bb,string_kind(kind))
        for name,typ,slot,values in rules:
            match=bb.branch(call('string_eq',data(key),c.string(name)))
            coerced=c.type_test(node('coerce',type=typ,occurrence='3' if typ in ('item','function') else '2'),match,seq)
            if values:
                text=data(element(coerced,ZERO));mode=match.bind(END)
                for i,spelling in enumerate(values):
                    match.branch(call('string_eq',text,c.string(spelling))).set(mode,lit(i))
                require(match,op('ne',mode,END),'FOJS0005')
                match.write(config,lit(slot),mode)
            elif name=='fallback':
                present=match.branch(read(coerced));fn=present.bind(element(coerced,ZERO))
                require(present,eq(call('functionArity',fn),ONE));present.write(config,lit(slot),fn)
            elif slot is not None:
                match.write(config,lit(slot),coerced if name=='null' else data(element(coerced,ZERO)))
            # The liberal option permits implementation-defined extensions.
            # Like SXML's JSON reader, this reader accepts the RFC 8259 grammar.
            bb=match.child(node('else'))
        bb.bind(fail('XPTY0004'))
    each(supplied,table,decode)
    require(b,op('not',both(field(config,ESCAPE),op('ne',field(config,FALLBACK),ZERO))),'FOJS0005')
    if xml:
        validation=b.branch(field(config,5))
        require(validation,op('ne',field(config,DUPLICATES),ONE),'FOJS0005')
        validation.bind(op('fail',c.error_number('FOJS0004')))
        b.branch(eq(field(config,DUPLICATES),END)).write(config,lit(DUPLICATES),ONE)
    return config


def register(c,configured,xml=False):
    suffix=('Xml' if xml else '')+('WithOptions' if configured else '')
    name='jsonRead'+suffix
    if c.program.find(f"function[@name='{name}']") is not None:return name
    from .map_index import register as map_index
    map_index(c)

    def peek(p):return call('jsonPeek',p)
    def advance(b,p,n=ONE):b.write(p,ONE,op('add',data(p),n))
    def take(b,p):
        ch=b.bind(peek(p));syntax(b,op('ne',ch,END));advance(b,p);return ch
    def consume(b,p,char):
        syntax(b,eq(peek(p),lit(ord(char))));advance(b,p)
    def space(b,p):b.bind(call('jsonSpace',p))

    p=reg('p')
    if c.program.find("function[@name='jsonPeek']") is None:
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

    b=c.helper('jsonString'+suffix,['p']);consume(b,p,'"');buf=builder(b)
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
    short=unicode.child(node('else'));short.set(ch,END)
    for symbol,number in [('"',34),('\\',92),('/',47),('b',8),('f',12),('n',10),('r',13),('t',9)]:
        short.branch(eq(code,lit(ord(symbol)))).set(ch,lit(number))
    syntax(short,op('ne',ch,END))
    invalid=either(eq(ch,ZERO),either(between(ch,0xd800,0xdfff),between(ch,0xfffe,0xffff)))
    if configured:
        config=field(p,2)
        special=either(invalid,either(between(ch,0,31),either(between(ch,127,159),eq(ch,lit(92)))))
        escaped=loop.branch(both(field(config,ESCAPE),special))
        push(escaped,buf,lit(92));short_form=escaped.bind(ZERO)
        for scalar,letter in [(8,'b'),(12,'f'),(10,'n'),(13,'r'),(9,'t'),(92,chr(92))]:
            escaped.branch(eq(ch,lit(scalar))).set(short_form,lit(ord(letter)))
        short_escape=escaped.branch(short_form);push(short_escape,buf,short_form)
        hex_escape=short_escape.child(node('else'));push(hex_escape,buf,lit(117))
        for divisor in (4096,256,16,1):
            digit=op('mod',op('div',ch,lit(divisor)),lit(16))
            push(hex_escape,buf,element(c.string('0123456789ABCDEF'),digit))
        escaped.body.append(node('continue'))
    substitute=loop.branch(invalid)
    if configured:
        fn=field(config,FALLBACK);custom=substitute.branch(fn)
        spelling=custom.bind(call('slice',read(p),op('sub',data(p),lit(6)),lit(6)))
        c.invocations.add(1)
        seq=custom.bind(call('invoke1',field(p,3),field(p,4),fn,value(custom,STR,spelling)))
        atomic=c.type_test(node('coerce',type='atomic',occurrence='2'),custom,seq)
        append(custom,buf,custom.bind(call('itemText',element(atomic,ZERO))))
        custom.body.append(node('continue'))
    substitute.set(ch,lit(0xfffd))
    push(loop,buf,ch)
    result(b,finish(b,buf))

    if c.program.find("function[@name='jsonDigits']") is None:
        b=c.helper('jsonDigits',['p']);first=b.bind(data(p))
        loop=b.child(node('while',between(peek(p),48,57)));advance(loop,p)
        syntax(b,op('gt',data(p),first));result(b,ZERO)
    b=c.helper('jsonNumber'+suffix,['p']);start=b.bind(data(p))
    advance(b.branch(eq(peek(p),lit(45))),p)
    zero=b.branch(eq(peek(p),lit(48)));advance(zero,p)
    more=zero.child(node('else'));more.bind(call('jsonDigits',p))
    frac=b.branch(eq(peek(p),lit(46)));advance(frac,p);frac.bind(call('jsonDigits',p))
    mark=b.bind(peek(p));has_exponent=b.bind(either(eq(mark,lit(69)),eq(mark,lit(101))));exp=b.branch(has_exponent)
    advance(exp,p);sign=exp.bind(peek(p));advance(exp.branch(either(eq(sign,lit(45)),eq(sign,lit(43)))),p)
    exp.bind(call('jsonDigits',p))
    lexical=b.bind(call('slice',read(p),start,op('sub',data(p),start)))
    if xml:
        result(b,value(b,STR,lexical))
    else:
        if configured:
            mode=field(field(p,2),NUMBER_FORMAT)
            exact=b.branch(both(mode,op('not',has_exponent)))
            decimal=exact.bind(call('parseDecimal',lexical));syntax(exact,decimal)
            integral=exact.branch(op('not',data(data(decimal))));result(integral,integral.vector([read(data(decimal))]))
            result(exact,exact.vector([decimal]))
        bits=b.bind(op('fp-parse',ZERO,lexical));syntax(b,bits)
        if configured:
            as_decimal=b.branch(eq(mode,ONE))
            require(as_decimal,op('lt',op('fp-calc',ZERO,lit(9),bits,ZERO),lit(2)),'FOCA0002')
            result(as_decimal,as_decimal.vector([as_decimal.bind(call('floatDecimal',box(as_decimal,DOUBLE,bits),ONE))]))
        result(b,value(b,DOUBLE,bits))

    # XML retains lexical numbers, member order and, optionally, duplicate keys.
    # Its intermediate arrays are read by the ordinary XQuery tree constructor.
    def xml_value(bb,kind,body):
        return value(bb,ARRAY,bb.vector([value(bb,STR,c.string(kind)),body]))
    def collection(bb,object_flag,table):
        if not xml:
            return bb.vector([collection_box(bb,op('add',lit(ARRAY),object_flag),table,object_flag)])
        result_seq=bb.bind(c.empty)
        obj=bb.branch(object_flag);pairs=builder(obj)
        def entry(inner,pair,_):
            push(inner,pairs,value(inner,ARRAY,inner.vector([inner.vector([read(pair)]),data(pair)])))
        each(obj,table,entry)
        obj.set(result_seq,xml_value(obj,'map',value(obj,ARRAY,finish(obj,pairs))))
        arr=obj.child(node('else'));arr.set(result_seq,xml_value(arr,'array',value(arr,ARRAY,table)))
        return result_seq

    params=['config','state','active'] if configured else []
    b=c.helper(name,['text',*params]);text=reg('text');p=b.record([text,ZERO,*map(reg,params)])
    advance(b.branch(eq(peek(p),lit(0xfeff))),p)
    frame=b.bind(ZERO);parsed=b.bind(c.empty)
    # state 0 expects a value, 1 an object key and 2 a completed value.
    state=b.bind(ZERO);loop=b.child(node('while',ONE));space(loop,p)
    key=loop.branch(eq(state,ONE));key.write(frame,lit(4),box(key,STR,key.bind(call('jsonString'+suffix,p))))
    space(key,p);consume(key,p,':');key.set(state,ZERO);space(key,p)
    item=loop.branch(eq(state,ZERO));ch=item.bind(peek(p))
    container=item.branch(either(eq(ch,lit(91)),eq(ch,lit(123))))
    advance(container,p);object_flag=container.bind(eq(ch,lit(123)));members=builder(container)
    index=container.bind(ZERO);obj=container.branch(object_flag);obj.set(index,obj.record([ZERO,ZERO,ZERO]))
    container.set(frame,container.record([frame,object_flag,members,index,ZERO]))
    space(container,p);next_ch=container.bind(peek(p))
    empty=container.branch(either(both(object_flag,eq(next_ch,lit(125))),
                                  both(op('not',object_flag),eq(next_ch,lit(93)))))
    advance(empty,p);empty.set(parsed,collection(empty,object_flag,c.empty))
    empty.set(frame,read(frame));empty.set(state,lit(2))
    filled=empty.child(node('else'));filled.set(state,object_flag);filled.body.append(node('continue'))
    leaf=container.child(node('else'))
    string=leaf.branch(eq(ch,lit(34)));chars=value(string,STR,string.bind(call('jsonString'+suffix,p)))
    string.set(parsed,xml_value(string,'string',chars) if xml else chars)
    other=string.child(node('else'))
    for spelling,constant in [('true',1),('false',0),('null',None)]:
        literal=other.branch(eq(ch,lit(ord(spelling[0]))))
        syntax(literal,call('slice_eq',text,data(p),c.string(spelling)));advance(literal,p,lit(len(spelling)))
        null=field(reg('config'),NULL) if configured else c.empty
        if xml:
            token=xml_value(literal,'null',c.empty) if constant is None else xml_value(literal,'boolean',value(literal,STR,c.string(spelling)))
        else:token=null if constant is None else value(literal,BOOL,lit(constant))
        literal.set(parsed,token)
        other=literal.child(node('else'))
    number=other.bind(call('jsonNumber'+suffix,p))
    other.set(parsed,xml_value(other,'number',number) if xml else number);leaf.set(state,lit(2))

    # Attach a completed value, then close, continue, or return the root.
    space(loop,p);root=loop.branch(op('not',frame));syntax(root,eq(peek(p),END));result(root,parsed)
    object_flag=loop.bind(data(frame));members=loop.bind(field(frame,2))
    obj=loop.branch(object_flag);key=obj.bind(field(frame,4))
    slot=obj.bind(call('mapAssemblySlot',field(frame,3),members,key))
    fresh=obj.branch(op('not',read(slot)));entry=fresh.record([key,parsed]);push(fresh,members,entry);fresh.write(slot,ZERO,entry)
    if configured or xml:
        duplicate=fresh.child(node('else'));mode=field(reg('config'),DUPLICATES) if configured else ONE
        require(duplicate,op('ne',mode,lit(2)),'FOJS0003')
        update=duplicate.branch(eq(mode,ONE))
        if xml:push(update,members,update.record([key,parsed]))
        else:update.write(read(slot),ONE,parsed)
    push(obj.child(node('else')),members,parsed)
    end=take(loop,p);comma=loop.branch(eq(end,lit(44)));comma.set(state,object_flag);comma.body.append(node('continue'))
    syntax(loop,either(both(object_flag,eq(end,lit(125))),both(op('not',object_flag),eq(end,lit(93)))))
    table=finish(loop,members);loop.set(parsed,collection(loop,object_flag,table))
    loop.set(frame,read(frame));loop.set(state,lit(2))
    result(b,fail('FOJS0001'))
    return name
