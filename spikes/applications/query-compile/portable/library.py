"""Checked standard functions over word vectors, Unicode scalars and atomic items."""
from functools import lru_cache
from pathlib import Path
import subprocess
from .ir import call, element, lit, node, op, read
from .semantic import (FLOAT, DOUBLE, binary_kind, floating, ARRAY, BOOL, DEC, INT, MAP, NEG, QNAME, STR, WIDE, NODE, TEXT, UNTYPED, field, add1, append, both, box,
                       builder, data, each, either, eq, finish, nonzero, push, string_kind,
                       require, single, typed, value, vector_space)
from .integers import numeric as integer_kind
from .decimals import number_kind

Z, ONE = lit(0), lit(1)

@lru_cache(maxsize=2)
def case_rows(name):
    exe=Path(__file__).resolve().parents[1]/'build/frontend'
    rows=subprocess.check_output([exe,'--'+name+'-data'],text=True).splitlines()
    cells=[]
    for row in rows:
        key,*mapping=map(int,row.split())
        cells.extend([key,len(mapping),*mapping,*([0]*(3-len(mapping)))])
    return cells

def case_lookup(c,name):
    from .ir import reg
    from .semantic import result
    fn='upperMapping' if name=='upper-case' else 'lowerMapping'
    if getattr(c,fn,False):return fn
    setattr(c,fn,True);cells=case_rows(name);table=c.constant_words(cells)
    b=c.helper(fn,['ch']);ch=reg('ch');lo=b.bind(Z);hi=b.bind(lit(len(cells)//5))
    search=b.child(node('while',op('lt',lo,hi)))
    mid=search.bind(op('add',lo,op('div',op('sub',hi,lo),lit(2))))
    less=search.branch(op('lt',element(table,op('mul',mid,lit(5))),ch))
    less.set(lo,add1(mid));less.child(node('else')).set(hi,mid)
    offset=b.bind(op('mul',lo,lit(5)))
    hit=b.branch(both(op('lt',offset,read(table)),eq(element(table,offset),ch)))
    result(hit,op('add',table,op('add',offset,lit(2))));result(b,Z);return fn

def case_text(c,b,text,name):
    fn=case_lookup(c,name);out=builder(b)
    def character(bb,ch,i):
        row=bb.bind(call(fn,ch));mapped=bb.branch(row)
        each(mapped,row,lambda cc,cp,j:push(cc,out,cp));push(mapped.child(node('else')),out,ch)
    each(b,text,character);return finish(b,out)

def unicode_search(c,b,name,text,needle):
    from .ir import reg
    from .semantic import result
    fn='lowerMatchEnd'
    if not getattr(c,fn,False):
        setattr(c,fn,True)
        bb=c.helper(fn,['text','at','needle']);raw,at,pat=map(reg,['text','at','needle'])
        j=bb.bind(Z);scan=bb.child(node('while',op('lt',j,read(pat))))
        result(scan.branch(eq(at,read(raw))),Z);ch=scan.bind(element(raw,at));row=scan.bind(call(case_lookup(c,'lower-case'),ch))
        hit=scan.branch(row);result(hit.branch(op('gt',read(row),op('sub',read(pat),j))),Z)
        def compare(cc,cp,i):
            result(cc.branch(op('ne',cp,element(pat,j))),Z);cc.set(j,add1(j))
        each(hit,row,compare);plain=hit.child(node('else'));compare(plain,ch,Z)
        scan.set(at,add1(at));result(bb,add1(at))
    part=case_text(c,b,needle,'lower-case')
    last=name.endswith('-last');boolean=name in ('contains','starts-with','ends-with')
    out=b.bind(Z if boolean else c.empty_string)
    def probe(bb,index):
        start=op('sub',read(text),index) if last else index
        end=bb.bind(call(fn,text,start,part))
        found=bb.branch(eq(end,add1(read(text))) if name=='ends-with' else nonzero(end))
        if boolean:found.set(out,ONE)
        elif name.startswith('substring-before'):found.set(out,call('slice',text,Z,start))
        else:
            stop=found.bind(op('sub',end,ONE));found.set(out,call('slice',text,stop,op('sub',read(text),stop)))
        found.body.append(node('break'))
    b.loop(ONE if name=='starts-with' else add1(read(text)),probe)
    return value(b,BOOL if boolean else STR,out)

def builtin(c,ns,name,args,b,default):
    if (ns=='fn' and name=='deep-equal' and len(args)==2 or
        ns=='array' and name=='index-of' and len(args) in (2,3)):
        from .deep_equal import compare
        return compare(c,ns,args,b,default)
    from .uri_strings import NAMES as uri_names,lower as uri_string
    if ns=='fn' and name in uri_names and len(args)==1:return uri_string(c,b,name,args[0])
    if ns=='fn' and name=='graphemes' and len(args)==1:
        from .graphemes import segment
        return segment(c,b,args[0])
    if ns=='fn' and name in ('contains-token','collation-key','collation-available'):
        from .collation_functions import builtin as collation_builtin
        return collation_builtin(c,name,args,b,default)
    if ns=='fn' and name=='replicate' and len(args)==2:
        sequence, count = args
        amount = single(b, count)
        require(b, integer_kind(read(amount)))
        require(b, op('ne', read(amount), lit(NEG)))
        out = b.bind(c.empty)
        present = b.branch(read(sequence))
        # A positive multiple wider than an address cannot fit the word arena.
        present.branch(eq(read(amount), lit(WIDE))).bind(op('fail', lit(2)))
        copies = data(amount)
        present.set(out, vector_space(present, op('mul', read(sequence), copies)))
        def copy(block, index):
            offset = block.bind(op('mul', index, read(sequence)))
            each(block, sequence, lambda inner, item, i: inner.write(out, add1(op('add', offset, i)), item))
        present.loop(copies, copy)
        return out
    if ns in ('array','fn') and name=='slice' and 1<=len(args)<=4:
        from .slicing import slice_items
        return slice_items(c,b,ns=='array',args)
    from .collection_ops import builtin as collection_builtin
    collection = collection_builtin(c,ns,name,args,b)
    if collection is not None:return collection
    arity=len(args)
    from .node_functions import NAMES as node_names,builtin as node_builtin
    if ns=='fn' and name in node_names:return node_builtin(c,b,name,args)
    if ns=='fn' and name=='unordered' and arity==1:return args[0]
    if ns=='fn' and name=='insert-separator' and arity==2:
        out=builder(b)
        def separate(bb,it,i):
            append(bb.branch(i),out,args[1]);push(bb,out,it)
        each(b,args[0],separate)
        return finish(b,out)
    if ns=='fn' and name=='index-of-substring' and arity==2:
        text=c.string_of(b,args[0]);needle=c.string_of(b,args[1]);out=builder(b)
        fits=b.branch(op('ge',read(text),read(needle)))
        def position(bb,i):
            hit=bb.branch(call('slice_eq',text,i,needle));push(hit,out,box(hit,INT,add1(i)))
        fits.loop(add1(op('sub',read(text),read(needle))),position)
        return finish(b,out)
    if ns=='fn' and name=='void' and arity<=1:return c.empty
    if ns=='fn' and name=='function-arity' and arity==1:
        return value(b,INT,call('functionArity',single(b,args[0])))
    if ns=='fn' and name=='error' and arity<=3:
        from .error_details import raise_error
        return raise_error(c,b,args)
    if ns=='fn' and ((name in ('expanded-QName','in-scope-prefixes','in-scope-namespaces') and arity==1)
                     or (name in ('resolve-QName','namespace-uri-for-prefix') and arity==2)):
        from .namespaces import builtin as namespace_builtin
        return namespace_builtin(c,b,name,args)
    if ns=='fn' and name=='QName' and arity==2:
        from .namespaces import split_name
        uri=c.string_of(b,args[0]);lex=typed(b,single(b,args[1]),STR)
        prefix,local=split_name(c,b,lex)
        require(b,either(op('not',read(prefix)),read(uri)),'FOCA0002')
        return value(b,QNAME,b.record([local,uri,prefix]))
    if ns=='fn' and name=='number' and arity==1:
        nan=c.struct([DOUBLE,int(c.struct([0,0x7ff80000]).get('value'))])
        v=b.bind(nan);given=b.branch(read(args[0]));it=single(given,args[0])
        nd=given.branch(eq(read(it),lit(NODE)));nd.set(it,box(nd,UNTYPED,field(data(it),6)))
        converted=given.bind(call('toFloating',lit(DOUBLE),it))
        given.branch(converted).set(v,converted)
        return b.vector([v])
    if ns=='math' and name in ('pi','e') and arity==0:
        bits=[0x54442d18,0x400921fb] if name=='pi' else [0x8b145769,0x4005bf0a]
        return value(b,DOUBLE,c.struct(bits))
    if ns=='fn' and name=='data' and arity==1:return b.bind(call('atomizeSeq',args[0]))
    if ns=='fn' and name=='atomic-equal' and arity==2:
        return value(b,BOOL,call('sameMapKey',single(b,args[0]),single(b,args[1]),Z))
    if ns=='math' and name=='sqrt' and arity==1:
        out=b.bind(c.empty);yes=b.branch(read(args[0]));it=single(yes,args[0])
        converted=yes.bind(call('toFloating',lit(DOUBLE),it));require(yes,converted)
        yes.set(out,value(yes,DOUBLE,op('fp-sqrt',data(converted))))
        return out
    if ns=='math':
        from .math_functions import UNARY
        if name in UNARY and arity==1 or name in ('atan2','pow') and arity==2:
            out=b.bind(c.empty);yes=b.branch(read(args[0]))
            def operand(arg):
                v=single(yes,arg);require(yes,number_kind(read(v)))
                return data(yes.bind(call('toFloating',lit(DOUBLE),v)))
            operands=[operand(a) for a in args]
            if name=='pow':
                exponent=single(yes,args[1]);k=read(exponent)
                parity=yes.bind(Z);integer=yes.branch(integer_kind(k))
                word=integer.branch(eq(k,lit(INT)));word.set(parity,add1(op('mod',data(exponent),lit(2))))
                wide=word.child(node('else'));digits=data(exponent)
                wide.set(parity,add1(op('mod',read(digits,read(digits)),lit(2))))
                operands.append(parity)
            yes.set(out,value(yes,DOUBLE,node('fp-math',*operands,name=name)))
            return out
    if not arity:return None
    s=args[0]
    if ns=='xslt-private' and name=='merge-text-nodes' and arity==1:
        out=builder(b);first=b.bind(Z);chars=b.bind(Z)
        def flush(bb):
            pending=bb.branch(first);merged=pending.branch(chars)
            push(merged,out,box(merged,UNTYPED,finish(merged,chars)))
            push(merged.child(node('else')),out,first);pending.set(first,Z);pending.set(chars,Z)
        def item(bb,it,i):
            text=bb.branch(both(eq(read(it),lit(NODE)),eq(read(data(it)),lit(TEXT))))
            raw=field(data(it),6);nonempty=text.branch(read(raw))
            more=nonempty.branch(first);start=more.branch(op('not',chars));start.set(chars,builder(start))
            append(start,chars,field(data(first),6));append(more,chars,raw)
            nonempty_first=more.child(node('else'));nonempty_first.set(first,it)
            other=text.child(node('else'));flush(other);push(other,out,it)
        each(b,s,item);flush(b);return finish(b,out)
    if ns=='fn' and name in ('substring','subsequence') and arity in (2,3):
        vec=c.string_of(b,s) if name=='substring' else s
        zero=c.atomic_constant(INT,0);one=c.atomic_constant(INT,1)
        def integral(bb,seq):
            it=single(bb,seq);x=bb.bind(it);dec=bb.branch(eq(read(it),lit(DEC)))
            r=dec.bind(call('roundNumber',it,zero,lit(5)));dec.set(x,read(data(r)))
            if c.floats:
                fp=bb.branch(floating(read(it)))
                widened=fp.bind(call('toFloating',lit(DOUBLE),it))
                fp.set(x,call('roundNumber',widened,zero,lit(5)))
            require(bb,number_kind(read(x)));return x
        def offset(bb,pos,nan_at_end):
            o=bb.bind(Z)
            if c.floats:
                fp=bb.branch(floating(read(pos)))
                order=fp.bind(call('numberOp',lit(6),pos,one))
                if nan_at_end:fp.branch(eq(order,lit(3))).set(o,read(vec))
                above=fp.branch(eq(order,lit(2)))
                beyond=above.branch(op('ge',call('numberOp',lit(6),pos,box(above,INT,add1(read(vec)))),ONE))
                beyond.set(o,read(vec));inside=beyond.child(node('else'))
                finite=inside.bind(call('floatDecimal',pos,lit(2)))
                inside.set(o,op('sub',data(read(data(finite))),ONE))
            word=bb.branch(both(eq(read(pos),lit(INT)),nonzero(data(pos))))
            word.set(o,op('sub',data(pos),ONE))
            bb.branch(either(eq(read(pos),lit(WIDE)),op('gt',o,read(vec)))).set(o,read(vec));return o
        start=integral(b,args[1]);first=offset(b,start,True);end=b.bind(read(vec))
        if arity==3:
            yes=b.branch(read(args[2]));limit=yes.bind(call('numberOp',Z,start,integral(yes,args[2])))
            yes.set(end,offset(yes,limit,False))
        b.branch(op('lt',end,first)).set(end,first)
        result=b.bind(call('slice',vec,first,op('sub',end,first)))
        return value(b,STR,result) if name=='substring' else result
    if ns=='fn' and arity==1 and name in ('identity','trunk','foot','characters'):
        if name=='identity':return s
        out=b.bind(c.empty)
        if name=='characters':
            chars=c.string_of(b,s);out=vector_space(b,read(chars))
            each(b,chars,lambda bb,ch,i:bb.write(out,add1(i),box(bb,STR,bb.vector([ch]))));return out
        yes=b.branch(read(s))
        yes.set(out,yes.vector([read(s,read(s))]) if name=='foot' else call('slice',s,Z,op('sub',read(s),ONE)))
        return out
    if ns=='fn' and arity==2 and name=='items-at':
        out=builder(b)
        def take(bb,pos,i):
            require(bb,integer_kind(read(pos)))
            p=data(pos);yes=bb.branch(both(eq(read(pos),lit(INT)),both(p,op('le',p,read(s)))))
            push(yes,out,read(s,p))
        each(b,args[1],take);return finish(b,out)
    if ns=='fn' and name=='parse-integer' and arity in (1,2):
        out=b.bind(c.empty);yes=b.branch(read(s));text=typed(yes,single(yes,s),STR)
        radix=yes.bind(c.atomic_constant(INT,10))
        if arity==2:
            supplied=yes.branch(read(args[1]));it=single(supplied,args[1])
            require(supplied,integer_kind(read(it)));supplied.set(radix,it)
        base=data(radix);require(yes,both(eq(read(radix),lit(INT)),both(op('ge',base,lit(2)),op('le',base,lit(36)))),'FORG0011')
        n=yes.bind(c.atomic_constant(INT,0));neg=yes.bind(Z);signed=yes.bind(Z);seen=yes.bind(Z)
        def consume(bb,ch,i):
            skip=either(eq(ch,lit(95)),either(eq(ch,lit(32)),either(eq(ch,lit(13)),both(op('ge',ch,lit(9)),op('le',ch,lit(10))))))
            bb=bb.branch(op('not',skip))
            sign=bb.branch(both(op('not',either(signed,seen)),either(eq(ch,lit(43)),eq(ch,lit(45)))))
            sign.set(signed,ONE);sign.set(neg,eq(ch,lit(45)))
            other=sign.child(node('else'));d=other.bind(lit(36))
            for lo,hi,bias in ((48,57,48),(65,90,55),(97,122,87)):
                other.branch(both(op('ge',ch,lit(lo)),op('le',ch,lit(hi)))).set(d,op('sub',ch,lit(bias)))
            require(other,op('lt',d,base),'FORG0012');other.set(seen,ONE)
            scaled=other.bind(call('integerOp',lit(2),n,radix))
            other.set(n,call('integerOp',Z,scaled,box(other,INT,d)))
        each(yes,text,consume);require(yes,seen,'FORG0012')
        yes.branch(neg).set(n,call('integerOp',ONE,c.atomic_constant(INT,0),n))
        yes.set(out,yes.vector([n]));return out
    if ns=='fn' and name=='normalize-unicode' and arity in (1,2):
        from .normalization import register
        register(c);text=c.string_of(b,s);form=b.bind(ONE)
        if arity==2:
            yes=b.branch(read(args[1]));raw=typed(yes,single(yes,args[1]),STR)
            label=case_text(c,yes,yes.bind(call('normalize',raw)),'upper-case');yes.set(form,lit(6))
            for i,word in enumerate(('','NFC','NFD','NFKC','NFKD','FULLY-NORMALIZED')):
                yes.branch(call('string_eq',label,c.string(word))).set(form,lit(i))
            require(yes,op('lt',form,lit(6)),'FOCH0003')
        return value(b,STR,call('unicodeNormalize',text,form))
    if ns=='fn' and name in ('upper-case','lower-case') and arity==1:
        return value(b,STR,case_text(c,b,c.string_of(b,s),name))
    if ns=='fn' and name=='char' and arity==1:
        from .character_refs import character
        return character(c,b,s)
    if ns=='fn' and name=='codepoints-to-string' and arity==1:
        text=vector_space(b,read(s))
        def char(bb,it,i):
            require(bb,integer_kind(read(it)));require(bb,eq(read(it),lit(INT)),'FOCH0001')
            ch=data(it)
            from .character_refs import permitted
            require(bb,permitted(ch),'FOCH0001');bb.write(text,add1(i),ch)
        each(b,s,char);return value(b,STR,text)
    if ns=='fn' and name=='translate' and arity==3:
        text=c.string_of(b,s);old=c.string_of(b,args[1]);new=c.string_of(b,args[2]);out=builder(b)
        def char(bb,ch,i):
            pos=bb.bind(Z);scan=bb.child(node('while',op('lt',pos,read(old))))
            scan.branch(eq(element(old,pos),ch)).body.append(node('break'));scan.set(pos,add1(pos))
            miss=bb.branch(eq(pos,read(old)));push(miss,out,ch)
            hit=miss.child(node('else'));push(hit.branch(op('lt',pos,read(new))),out,element(new,pos))
        each(b,text,char);return value(b,STR,finish(b,out))
    if ns=='fn' and name in ('exactly-one','one-or-more','zero-or-one') and arity==1:
        test,error={'exactly-one':(eq(read(s),ONE),'FORG0005'),'one-or-more':(nonzero(read(s)),'FORG0004'),
                    'zero-or-one':(op('le',read(s),ONE),'FORG0003')}[name]
        require(b,test,error);return s
    if ns=='fn' and name in ('all-equal','all-different','index-of') and arity in ((2,3) if name=='index-of' else (1,2)):
        explicit=arity==(3 if name=='index-of' else 2)
        mode=c.collation(b,args[-1] if explicit else None,default)
        if name=='index-of':
            target=single(b,args[1]);out=builder(b)
            def match(bb,it,i):
                hit=bb.branch(call('sameAtomic',it,target,mode));push(hit,out,box(hit,INT,add1(i)))
            each(b,s,match);return finish(b,out)
        ok=b.bind(ONE)
        def check(bb,it,i):
            if name=='all-equal':bb.set(ok,call('sameAtomic',it,element(s,Z),mode))
            else:
                def previous(cc,j):
                    hit=cc.branch(call('sameAtomic',it,element(s,j),mode));hit.set(ok,Z);hit.body.append(node('break'))
                bb.loop(i,previous)
            bb.branch(op('not',ok)).body.append(node('break'))
        each(b,s,check);return value(b,BOOL,ok)
    if ns=='map' and (name in ('get','contains') and arity==2 or name=='get' and arity==3):
        pairs=typed(b,single(b,s),MAP);slot=b.bind(call('mapSlot',pairs,single(b,args[1])))
        if name=='contains':return value(b,BOOL,nonzero(slot))
        out=b.bind(args[2] if arity==3 else c.empty);b.branch(slot).set(out,data(read(pairs,slot)));return out
    if ns=='map' and (name=='keys' and arity==1 or name=='remove' and arity==2):
        pairs=typed(b,single(b,s),MAP);out=builder(b)
        def pair(bb,p,i):
            if name=='keys':push(bb,out,read(p));return
            keep=bb.bind(ONE)
            def probe(cc,key,j):
                hit=cc.branch(call('sameMapKey',key,read(p),Z));hit.set(keep,Z);hit.body.append(node('break'))
            each(bb,args[1],probe);push(bb.branch(keep),out,p)
        each(b,pairs,pair);seq=finish(b,out)
        if name=='keys':return seq
        output=b.bind(s)
        changed=b.branch(op('ne',read(seq),read(pairs)))
        changed.set(output,value(changed,MAP,seq))
        return output
    if ns=='array' and name=='get' and arity==2:
        arr=typed(b,single(b,s),ARRAY);index=single(b,args[1])
        require(b,integer_kind(read(index)));require(b,eq(read(index),lit(INT)),'FOAY0001')
        p=data(index);require(b,both(p,op('le',p,read(arr))),'FOAY0001');return b.bind(read(arr,p))
    if ns=='array' and name in ('head','tail','foot','trunk','reverse','join') and arity==1:
        if name=='join':
            out=builder(b);each(b,s,lambda bb,it,i:append(bb,out,typed(bb,it,ARRAY)))
            return value(b,ARRAY,finish(b,out))
        arr=typed(b,single(b,s),ARRAY);n=b.bind(read(arr))
        if name in ('head','tail','foot','trunk'):
            require(b,nonzero(n),'FOAY0001')
            if name=='head':return b.bind(element(arr,Z))
            if name=='foot':return b.bind(read(arr,n))
            return value(b,ARRAY,call('slice',arr,Z if name=='trunk' else ONE,op('sub',n,ONE)))
        out=vector_space(b,n);each(b,arr,lambda bb,it,i:bb.write(out,op('sub',n,i),it));return value(b,ARRAY,out)
    if ns in ('fn','array') and (name=='remove' and arity==2 or name=='insert-before' and arity==3):
        arr=ns=='array';items=typed(b,single(b,s),ARRAY) if arr else s
        n=b.bind(read(items));out=builder(b)
        if name=='insert-before':
            pos=single(b,args[1]);require(b,integer_kind(read(pos)))
            index=b.bind(n);k=b.bind(read(pos));v=b.bind(data(pos))
            if arr:require(b,both(eq(k,lit(INT)),both(v,op('le',v,add1(n)))),'FOAY0001')
            b.branch(either(eq(k,lit(NEG)),both(eq(k,lit(INT)),eq(v,Z)))).set(index,Z)
            fits=b.branch(both(eq(k,lit(INT)),both(v,op('le',v,add1(n)))));fits.set(index,op('sub',v,ONE))
            def insert(bb,i):
                hit=bb.branch(eq(i,index))
                if arr:push(hit,out,args[2])
                else:append(hit,out,args[2])
                push(bb.branch(op('lt',i,n)),out,element(items,i))
            b.loop(add1(n),insert)
        else:
            excluded=vector_space(b,n)
            b.loop(n,lambda bb,i:bb.write(excluded,add1(i),Z))
            def exclude(bb,pos,i):
                require(bb,integer_kind(read(pos)));p=data(pos)
                valid=both(eq(read(pos),lit(INT)),both(p,op('le',p,n)))
                if arr:require(bb,valid,'FOAY0001')
                bb.branch(valid).write(excluded,p,ONE)
            each(b,args[1],exclude)
            each(b,items,lambda bb,it,i:push(bb.branch(op('not',element(excluded,i))),out,it))
        seq=finish(b,out);return value(b,ARRAY,seq) if arr else seq
    if ns=='fn' and (name in ('abs','ceiling','floor') and arity==1 or
                     name=='round' and 1<=arity<=3 or name=='round-half-to-even' and arity in (1,2)):
        from .decimals import MODES
        out=b.bind(c.empty);yes=b.branch(read(s));it=single(yes,s);require(yes,number_kind(read(it)))
        it=c.base_integer(yes,it)
        if name=='abs':
            v=yes.bind(it);exact=yes
            if c.floats:
                fp=yes.branch(floating(read(it)));fp.set(v,fp.record([read(it),op('fp-calc',eq(read(it),lit(FLOAT)),lit(10),data(it),Z)]))
                exact=fp.child(node('else'))
            neg=exact.branch(eq(call('numberOp',lit(6),it,c.atomic_constant(INT,0)),Z))
            neg.set(v,call('numberOp',ONE,c.atomic_constant(INT,0),it))
        else:
            precision=yes.bind(c.atomic_constant(INT,0))
            if arity>=2:
                p=yes.branch(read(args[1]));p.set(precision,single(p,args[1]))
            mode=yes.bind(lit({'floor':0,'ceiling':1,'round':5,'round-half-to-even':8}[name]))
            if arity==3:
                supplied=yes.branch(read(args[2]));text=typed(supplied,single(supplied,args[2]),STR)
                supplied.set(mode,lit(len(MODES)))
                for i,label in enumerate(MODES):supplied.branch(call('string_eq',text,c.string(label))).set(mode,lit(i))
                require(supplied,op('lt',mode,lit(len(MODES))))
            v=yes.bind(call('roundNumber',it,precision,mode))
        yes.set(out,yes.vector([v]));return out
    if ns=='fn' and (name in ('sum','min','max') and arity in (1,2) or name=='avg' and arity==1):
        s=b.bind(call('atomizeSeq',s));total=b.bind(c.atomic_constant(INT,0))
        from .durations import arithmetic_operation, duration_kind
        if name in ('avg','sum'):
            def item(bb,it,i):
                if c.untyped:c.promote_untyped(bb,it)
                numeric=number_kind(read(it))
                valid=numeric
                if c.durations:valid=either(numeric,both(duration_kind(read(it)),op('ne',read(it),lit(28))))
                require(bb,valid,'FORG0006')
                first=bb.branch(op('not',i));first.set(total,it)
                more=first.child(node('else'))
                if c.durations:
                    require(more,either(both(numeric,number_kind(read(total))),eq(read(total),read(it))),'FORG0006')
                    duration=more.branch(duration_kind(read(it)))
                    duration.set(total,arithmetic_operation(c,duration,'add',total,it))
                    more=duration.child(node('else'))
                more.set(total,call('numberOp',Z,total,it))
            each(b,s,item)
            out=b.bind(args[1] if arity==2 else b.vector([total]) if name=='sum' else c.empty)
            yes=b.branch(read(s))
            if name=='avg':
                count=box(yes,INT,read(s))
                numeric=yes
                if c.durations:
                    duration=yes.branch(duration_kind(read(total)))
                    duration.set(total,arithmetic_operation(c,duration,'divide',total,count))
                    numeric=duration.child(node('else'))
                numeric.set(total,call('numberOp',lit(5),total,count))
            yes.set(out,yes.vector([total]));return out
        mode=c.collation(b,args[1] if arity==2 else None,default)
        def item(bb,it,i):
            if c.untyped:c.promote_untyped(bb,it)
            k=read(it);valid=either(either(binary_kind(k),number_kind(k)),either(string_kind(k),either(eq(k,lit(QNAME)),eq(k,lit(BOOL)))))
            if c.calendars:
                from .calendar_values import calendar_kind
                valid=either(valid,calendar_kind(k))
            require(bb,either(valid,duration_kind(k)) if c.durations else valid,'FORG0006')
            if c.floats:
                from .floats import nan
                stop=bb.branch(nan(it));stop.set(total,it);stop.body.append(node('break'))
            first=bb.branch(op('not',i));first.set(total,it);next_=first.child(node('else'))
            compatible=either(eq(k,read(total)),either(both(string_kind(k),string_kind(read(total))),both(number_kind(k),number_kind(read(total)))))
            if c.calendars:
                from .calendar_values import compatible as calendar_compatible
                compatible=either(compatible,calendar_compatible(k,read(total)))
            if c.durations:compatible=either(compatible,both(duration_kind(k),duration_kind(read(total))))
            require(next_,either(compatible,both(binary_kind(k),binary_kind(read(total)))),'FORG0006')
            next_.branch(eq(call('compareAtomic',it,total,mode),lit(0 if name=='min' else 2))).set(total,it)
        each(b,s,item);out=b.bind(c.empty);yes=b.branch(read(s))
        yes.set(out,yes.vector([total]));return out
    return None
