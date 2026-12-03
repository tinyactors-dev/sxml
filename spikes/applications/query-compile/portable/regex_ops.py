"""Generate scalar loops for XPath regular expressions with known matching rules."""
from .semantic import (BOOL, STR, add1, both, box, builder, call, either, element, eq,
                       finish, lit, node, op, push, read, result, value)


def fixed_text(pattern):
    """Recognize concatenations of literal codepoints and XPath single-character escapes."""
    escapes = {c:c for c in r'\|.?*+(){}$-[]^#'}
    escapes.update(n='\n',r='\r',t='\t')
    chars=[]
    source=iter(pattern)
    for ch in source:
        if ch=='\\':
            escaped=next(source,None)
            if escaped not in escapes:return None
            chars.append(escapes[escaped])
        elif ch in '|.?*+(){}$[]^':return None
        else:chars.append(ch)
    return ''.join(chars)


def scan(c,b,name,text,pattern,space_run=False):
    """Search left to right with nonoverlapping matches; offsets count Unicode scalars."""
    tokenize=name=='tokenize'
    if tokenize:
        result(b.branch(op('not',read(text))),c.empty)
        tokens=builder(b)
        start=b.bind(lit(0))
    index=b.bind(lit(0))
    loop=b.child(node('while',op('le',index,read(text))))
    if space_run:
        def whitespace(pos):
            ch=element(text,pos)
            return either(either(eq(ch,lit(32)),eq(ch,lit(13))),
                          both(op('ge',ch,lit(9)),op('le',ch,lit(10))))

        # Guard the read itself: an empty or final input has no scalar here.
        length=loop.bind(lit(0))
        run=loop.child(node('while',op('lt',op('add',index,length),read(text))))
        run.branch(op('not',whitespace(op('add',index,length)))).body.append(node('break'))
        run.set(length,add1(length))
        matched=length
    else:
        length=read(pattern)
        matched=call('slice_eq',text,index,pattern)
    hit=loop.branch(matched)
    if not tokenize:
        result(hit,value(hit,BOOL,lit(1)))
        loop.set(index,add1(index))
        return value(b,BOOL,lit(0))

    # A zero-width separator at either edge contributes no outer empty token.
    emit=hit.branch(either(index,length))
    token=emit.bind(call('slice',text,start,op('sub',index,start)))
    push(emit,tokens,box(emit,STR,token))
    hit.set(start,op('add',index,length))
    hit.set(index,op('add',start,op('not',length)))
    miss=hit.child(node('else'))
    miss.set(index,add1(index))
    tail=b if space_run else b.branch(read(pattern))
    token=tail.bind(call('slice',text,start,op('sub',read(text),start)))
    push(tail,tokens,box(tail,STR,token))
    return finish(b,tokens)


def whitespace_tokens(c,b,arg):
    text=b.bind(call('normalize',c.string_of(b,arg)))
    return scan(c,b,'tokenize',text,c.string(' '))


def specialize(c,b,name,args):
    def known(arg):
        if arg.tag=='literal' and arg.get('value')==c.empty.get('value'):return ()
        seq=c.known_sequences.get(arg.get('value'))
        if seq is None:return None
        if not len(seq):return ()
        if len(seq)==1 and seq[0].tag=='string':
            return bytes.fromhex(seq[0].get('hex')).decode()
        return None

    required=3 if name=='replace' else 2
    flags=known(args[required]) if len(args)>required else ''
    pattern=known(args[1])
    if name=='tokenize' and pattern==():
        return c.operation(b,('tokenize','whitespace'),args[:1],lambda bb,s:whitespace_tokens(c,bb,s))
    if pattern==():return b.bind(op('fail',c.error_number('XPTY0004')))
    if flags==():flags=''
    if name=='replace':
        if not isinstance(pattern,str) or not isinstance(flags,str):return None
        from .regex_search import replacement
        return replacement(c,b,pattern,flags,args,known(args[2]))
    if name=='analyze-string':
        if not isinstance(pattern,str) or not isinstance(flags,str):return None
        from .regex_search import scan as ordered_scan, analyze
        return ordered_scan(c,b,name,pattern,flags,args[:1],analyze)
    if name in ('matching-segments','analyze-segments'):
        if not isinstance(pattern,str) or not isinstance(flags,str):return None
        from .regex_search import scan as ordered_scan, segments
        return ordered_scan(c,b,name,pattern,flags,args[:1],
                            lambda *inputs:segments(*inputs,gaps=name=='analyze-segments'))
    if name=='matches' and isinstance(pattern,str) and isinstance(flags,str):
        fast=all(ch in 'qms' for ch in flags) and ('q' in flags or fixed_text(pattern) is not None or pattern==r'\s+')
        if not fast:
            from .regex_automata import lower
            found=lower(c,b,pattern,flags,args[0])
            if found is not None:return found
            from .regex_search import scan as ordered_scan
            return ordered_scan(c,b,name,pattern,flags,args[:1],
                                lambda c,bb,text,slots,search,graph:value(bb,BOOL,search(bb,lit(0))))
    if name=='tokenize' and isinstance(pattern,str) and isinstance(flags,str):
        fast=all(ch in 'qms' for ch in flags) and ('q' in flags or fixed_text(pattern) is not None or pattern==r'\s+')
        if not fast:
            from .regex_search import scan as ordered_scan, tokenize
            return ordered_scan(c,b,name,pattern,flags,args[:1],tokenize)
    if flags is None or any(ch not in 'qms' for ch in flags):return None
    if 'q' in flags and pattern is None:
        def quoted(bb,s,p):
            if name=='tokenize':
                absent=bb.branch(op('not',read(p)))
                result(absent,c.operation(absent,('tokenize','whitespace'),[s],
                       lambda branch,arg:whitespace_tokens(c,branch,arg)))
            return scan(c,bb,name,c.string_of(bb,s),c.string_of(bb,p))
        return c.operation(b,(name,'dynamic-literal'),args[:2],quoted)
    if not isinstance(pattern,str):return None
    space_run='q' not in flags and pattern==r'\s+'
    literal=pattern if 'q' in flags else fixed_text(pattern)
    if literal is None and not space_run:return None
    return c.operation(b,(name,'regex-literal',literal,space_run),args[:1],
                       lambda bb,s:scan(c,bb,name,c.string_of(bb,s),c.string(literal or ''),space_run))
