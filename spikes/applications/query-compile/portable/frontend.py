"""Compositional lowering of a closed first-order XQuery data profile."""
import re
from .ir import Block, node, lit, reg, op, call, read, element


def need(test,why):
    if not test: raise ValueError(why)


def quoted(n):
    need(n.tag=='string_literal','expected a literal field name')
    s=n.text
    # Reject references until decoded with the static XML version.
    need('&' not in s and '\r' not in s,'entity references in literals outside profile')
    return s[1:-1].replace(s[0]*2,s[0])


def member(t):
    need(t.startswith(('array:','seq:')),'expected an array or sequence, got '+t)
    return t.split(':',1)[1]


def same(a,b):
    need(a==b,f'expected {b}, got {a}')


class Lower:
    def __init__(self,records,signatures):
        self.pool={}
        self.words=[]
        self.records=records
        self.signatures=signatures

    def expr(self,n,env,b,hint=None):
        try:
            return self.lower(n,env,b,hint)
        except ValueError as exc:
            if str(exc).startswith('line '): raise
            raise ValueError(f'line {n.get("line","?")}, {n.tag}: {exc}') from exc

    def constant(self,typ,value):
        if typ=='u32':
            need(type(value) is int and 0<=value<=0xffffffff,'invalid u32 constant')
            return lit(value)
        if typ=='bool':
            need(type(value) is bool,'invalid bool constant')
            return lit(int(value))
        if typ=='string': cells=[len(value),*map(ord,value)]
        elif typ.startswith(('array:','seq:')):
            cells=[len(value),*[int(self.constant(member(typ),v).get('value')) for v in value]]
        else:
            fields=self.records[typ]
            need(set(value)==set(fields),'constant record mismatch '+typ)
            cells=[int(self.constant(t,value[k]).get('value')) for k,t in fields.items()]
        key=(typ,tuple(cells))
        if key not in self.pool:
            self.pool[key]=2+len(self.words)
            self.words.extend(cells)
        return lit(self.pool[key])

    def tail(self,n,env,b,fn,result):
        if n.tag in ('enclosed_expression','parenthesized_expression') and len(n)==1:
            return self.tail(n[0],env,b,fn,result)
        if n.tag=='if_expression':
            t,v=self.expr(n[0],env,b)
            same(t,'bool')
            yes=b.branch(v)
            self.tail(n[1],env,yes,fn,result)
            self.tail(n[2],env,yes.child(node('else')),fn,result)
        elif n.tag=='flwor_expression' and all(c.tag=='let_clause' for c in n[:-1]):
            local=dict(env)
            for c in n[:-1]:
                for bind in c: local[bind[0][0].text]=self.expr(bind[-1],local,b)
            self.tail(n[-1][0],local,b,fn,result)
        elif n.tag=='function_call' and n[0].text==fn:
            ts=self.signatures[fn][1]
            need(len(n[1])==len(ts),'wrong tail-call arity')
            args=[]
            for x,t in zip(n[1],ts):
                tt,v=self.expr(x,env,b,t);same(tt,t);args.append(b.bind(v))
            for i,v in enumerate(args): b.set(reg('a'+str(i)),v)
            b.body.append(node('continue'))
        else:
            t,v=self.expr(n,env,b,result)
            same(t,result);b.body.append(node('return',v))

    def equal(self,t,a,c):
        if t=='string': return call('string_eq',a,c)
        need(t in ('u32','bool'),'comparison needs atomic values')
        return op('eq',a,c)

    def lower(self,n,env,b,hint):
        tag=n.tag
        def term(x,expected=None):
            typ,v=self.expr(x,env,b,expected)
            if expected: same(typ,expected)
            return v
        def emit(t,v): return t,b.bind(v)
        if tag in ('enclosed_expression','parenthesized_expression'):
            if not len(n):
                need(hint and hint.startswith('seq:'),'empty sequence needs a declared item type')
                return hint,b.vector([])
            return self.expr(n[0],env,b,hint)
        if tag=='relative_path_expression' and hasattr(self,'namespaces'):
            from .document import axis
            return axis(self,n,env,b)
        if tag=='integer_literal':
            v=int(n.text); need(0<=v<=0xffffffff,'literal exceeds u32')
            return 'u32',lit(v)
        if tag in ('double_literal','decimal_literal'):raise ValueError('unsupported unboxed numeric literal')
        if tag=='string_literal': return 'string',self.constant('string',quoted(n))
        if tag=='variable_reference':
            name=n[0].text
            need(name in env,'unbound variable '+name)
            return env[name]
        if tag=='context_value_reference':
            need('.' in env,'undefined focus')
            return env['.']
        if tag=='if_expression':
            test=term(n[0],'bool')
            result=b.bind(lit(0))
            yes=b.branch(test)
            typ,left=self.expr(n[1],env,yes,hint)
            yes.set(result,left)
            no=yes.child(node('else'))
            other,right=self.expr(n[2],env,no,typ)
            same(other,typ); no.set(result,right)
            return typ,result
        if tag in ('and_expression','or_expression'):
            left=term(n[0],'bool')
            result=b.bind(left)
            rhs=b.branch(left if tag=='and_expression' else op('not',left))
            rt,rv=self.expr(n[1],env,rhs,'bool')
            same(rt,'bool'); rhs.set(result,rv)
            return 'bool',result
        if tag=='comparison_expression':
            t,a=self.expr(n[0],env,b)
            u,c=self.expr(n[1],env,b)
            name=n.get('op')
            if name=='general_equal' and {t,u}=={'seq:string','string'}:
                sequence,key=(a,c) if t=='seq:string' else (c,a)
                return emit('bool',call('contains_string',sequence,key))
            if name=='general_equal' and (u.startswith('seq:') or t.startswith('seq:')):
                found=b.bind(lit(0))
                def pairs(block,typ,val,visit):
                    if typ.startswith('seq:'):
                        block.loop(read(val),lambda bb,i: visit(bb,member(typ),element(val,i)))
                    else: visit(block,typ,val)
                def left(bb,lt,lv):
                    def right(bbb,rt,rv):
                        same(lt,rt)
                        bbb.branch(self.equal(lt,lv,rv)).set(found,lit(1))
                    pairs(bb,u,c,right)
                pairs(b,t,a,left)
                return 'bool',found
            need(t not in ('f32','f64') and u not in ('f32','f64'),'unsupported unboxed floating comparison')
            same(t,u)
            if name in ('general_equal','value_equal','value_not_equal'):
                eq=self.equal(t,a,c)
                return emit('bool',op('not',eq) if name=='value_not_equal' else eq)
            same(t,'u32')
            ops={'value_less':'lt','value_greater':'gt','value_less_or_equal':'le','value_greater_or_equal':'ge'}
            need(name in ops,'unsupported comparison '+str(name))
            return emit('bool',op(ops[name],a,c))
        if tag in ('additive_expression','multiplicative_expression'):
            ops={'plus':'add','minus':'sub','multiply':'mul','integer_divide':'div','idiv':'div','modulo':'mod'}
            k=n.get('op')
            t,a=self.expr(n[0],env,b);u,c=self.expr(n[1],env,b)
            if t in ('f32','f64') or u in ('f32','f64'):
                native={'plus':'fp-add','minus':'fp-sub','multiply':'fp-mul','divide':'fp-div'}
                need(k in native and {t,u}<= {'u32','f32','f64'},'unsupported unboxed floating operation')
                fmt='f64' if 'f64' in (t,u) else 'f32'
                def operand(typ,v):
                    if v.tag=='fp-kernel':return v[0]
                    if typ=='u32':return node('fp-uint',v,format=fmt)
                    return node('fp-input',v,format=typ)
                expr=node(native[k],operand(t,a),operand(u,c))
                return fmt,node('fp-kernel',expr,format=fmt)
            need(k in ops,'unsupported arithmetic '+str(k))
            same(t,'u32');same(u,'u32')
            return emit('u32',op(ops[k],a,c))
        if tag=='lookup_expression':
            t,v=self.expr(n[0],env,b)
            key=n[1][0]
            if key.tag=='lookup_wildcard':
                need(t.startswith('array:'),'wildcard requires an array')
                return 'seq:'+member(t),v
            need(t in self.records and key.tag=='ncname','lookup requires a known record field')
            fields=self.records[t]; k=key.text
            need(k in fields,'absent field '+k)
            return emit(fields[k],read(v,lit(list(fields).index(k))))
        if tag=='dynamic_function_call':
            t,v=self.expr(n[0],env,b)
            need(t.startswith('array:') and len(n[1])==1,'expected unary array subscript')
            i=term(n[1][0],'u32')
            return emit(member(t),op('index',v,i))
        if tag=='direct_element_constructor':
            typ=hint
            need(typ in self.elements and self.elements[typ]==n[0].text,'element needs a matching declared layout')
            fields=self.records[typ]; values={}
            for attr in n[1:]:
                need(attr.tag=='direct_attribute' and len(attr)==2 and len(attr[1])==1,'expected a single attribute part')
                key=attr[0].text
                need(key in fields and key not in values and fields[key]=='string','expected declared string attribute')
                part=attr[1][0]
                if part.tag=='attribute_value_text':
                    need('&' not in part.text and '{' not in part.text and '}' not in part.text and
                         not any(c in part.text for c in '\r\n\t'), 'escaped attribute text outside profile')
                    values[key]=self.constant('string',part.text)
                else:
                    need(part.tag=='enclosed_expression','unsupported attribute value')
                    values[key]=term(part,'string')
            need(set(values)==set(fields),'missing attributes')
            return typ,b.record([values[k] for k in fields])
        if tag=='map_constructor':
            keys=[quoted(e[0]) for e in n]
            choices=[k for k,fields in self.records.items() if set(fields)==set(keys)]
            typ=hint if hint in choices else (choices[0] if len(choices)==1 else None)
            need(typ and len(set(keys))==len(keys),'record constructor needs a unique declared layout')
            fields=self.records[typ]
            values={k:term(e[1],fields[k]) for k,e in zip(keys,n)}
            return typ,b.record([values[k] for k in fields])
        if tag=='square_array_constructor':
            vals=[]; typ=member(hint) if hint and hint.startswith('array:') else None
            for x in n:
                t,v=self.expr(x,env,b,typ)
                if typ: same(t,typ)
                typ=t; vals.append(v)
            need(typ,'empty array needs a declared item type')
            return 'array:'+typ,b.vector(vals)
        if tag=='curly_array_constructor':
            item=member(hint) if hint and hint.startswith('array:') else None
            t,v=self.expr(n[0],env,b,'seq:'+item if item else None)
            if t.startswith('seq:'): return 'array:'+member(t),v
            return 'array:'+t,b.vector([v])
        if tag=='flwor_expression':
            # Preallocate a builder only when tuple iteration/filtering can change cardinality.
            if all(c.tag=='let_clause' for c in n[:-1]):
                local=dict(env)
                for clause in n[:-1]:
                    for bind in clause:
                        local[bind[0][0].text]=self.expr(bind[-1],local,b)
                return self.expr(n[-1][0],local,b,hint)
            acc=b.record([lit(0),lit(0),lit(0)])
            def clauses(ix,local,bb):
                c=n[ix]
                if c.tag=='return_clause':
                    t,v=self.expr(c[0],local,bb,member(hint) if hint and hint.startswith('seq:') else None)
                    if t.startswith('seq:'):
                        bb.loop(read(v),lambda child,i:child.bind(call('push',acc,element(v,i))))
                        return member(t)
                    bb.bind(call('push',acc,v)); return t
                if c.tag=='where_clause':
                    t,v=self.expr(c[0],local,bb)
                    same(t,'bool')
                    return clauses(ix+1,local,bb.branch(v))
                if c.tag=='let_clause':
                    local=dict(local)
                    for bind in c: local[bind[0][0].text]=self.expr(bind[-1],local,bb)
                    return clauses(ix+1,local,bb)
                need(c.tag=='for_clause' and len(c)==1,'unsupported FLWOR clause')
                bind=c[0]; need(bind.get('flags')=='0','allowing-empty outside profile')
                t,v=self.expr(bind[-1],local,bb)
                need(t.startswith('seq:'),'for requires a sequence')
                result=[]
                def body(child,i):
                    nested=dict(local)
                    nested[bind[0][0].text]=(member(t),child.bind(element(v,i)))
                    if len(bind)==3: nested[bind[1][0].text]=('u32',op('add',i,lit(1)))
                    result.append(clauses(ix+1,nested,child))
                bb.loop(read(v),body)
                return result[0]
            typ=clauses(0,dict(env),b)
            return emit('seq:'+typ,call('finish',acc))
        if tag=='sequence_expression':
            acc=b.record([lit(0),lit(0),lit(0)]); item=None
            for part in n:
                t,v=self.expr(part,env,b)
                it=member(t) if t.startswith('seq:') else t
                if item: same(item,it)
                item=it
                if t.startswith('seq:'):
                    b.loop(read(v),lambda bb,i:bb.bind(call('push',acc,element(v,i))))
                else:b.bind(call('push',acc,v))
            return emit('seq:'+item,call('finish',acc))
        if tag=='simple_map_expression':
            t,v=self.expr(n[0],env,b); need(t.startswith('seq:'),'expected sequence for simple map')
            acc=b.record([lit(0),lit(0),lit(0)]); result=[]
            def visit(bb,i):
                nested=dict(env);nested['.']=(member(t),element(v,i))
                nested['#position']=('u32',op('add',i,lit(1)))
                rt,rv=self.expr(n[1],nested,bb,member(hint) if hint and hint.startswith('seq:') else None)
                need(not rt.startswith('seq:'),'nested sequence map outside profile')
                result.append(rt);bb.bind(call('push',acc,rv))
            b.loop(read(v),visit)
            return emit('seq:'+result[0],call('finish',acc))
        if tag=='function_call':
            fn=n[0].text
            if fn.startswith('fn:'): fn=fn[3:]
            args=list(n[1])
            if fn in self.signatures:
                symbol,ts,ret=self.signatures[fn]
                need(len(args)==len(ts),'wrong arity')
                return emit(ret,call(symbol,*[term(x,t) for x,t in zip(args,ts)]))
            def arity(k): need(len(args)==k,f'{fn} needs {k} arguments')
            if fn in ('true','false'):
                arity(0); return 'bool',lit(int(fn=='true'))
            if fn=='string':
                arity(1); t,v=self.expr(args[0],env,b)
                if t in ('string','attribute'): return 'string',v
                need(t=='seq:attribute','string requires a supported atomic or attribute value')
                result=b.bind(self.constant('string',''))
                some=b.branch(read(v))
                some.set(result,element(v,lit(0)))
                some.branch(op('gt',read(v),lit(1))).bind(op('index',v,lit(0)))
                return 'string',result
            if fn=='not':
                arity(1); return emit('bool',op('not',term(args[0],'bool')))
            if fn in ('array:size','count','empty','exists','string-length'):
                arity(1); t,v=self.expr(args[0],env,b)
                if fn=='string-length': same(t,'string')
                if fn=='array:size': need(t.startswith('array:'),'expected array')
                size=read(v) if t.startswith('seq:') or fn in ('string-length','array:size') else lit(1)
                if fn in ('empty','exists'): return emit('bool',op('eq' if fn=='empty' else 'ne',size,lit(0)))
                return emit('u32',size)
            if fn in ('starts-with','substring-after') and len(args)==3:
                raise ValueError('explicit collation outside profile of unboxed string functions')
            if fn=='starts-with':
                arity(2); return emit('bool',call('slice_eq',term(args[0],'string'),lit(0),term(args[1],'string')))
            if fn=='string-to-codepoints':
                arity(1); return 'seq:u32',term(args[0],'string')
            if fn=='substring':
                arity(3); s=term(args[0],'string'); start=term(args[1],'u32'); length=term(args[2],'u32')
                offset=b.bind(lit(0)); size=b.bind(length)
                positive=b.branch(start)
                positive.set(offset,op('sub',start,lit(1)))
                zero=positive.child(node('else'))
                zero.branch(size).set(size,op('sub',size,lit(1)))
                pos=b.branch(op('gt',offset,read(s)))
                pos.set(offset,read(s))
                rest=b.bind(op('sub',read(s),offset))
                b.branch(op('gt',size,rest)).set(size,rest)
                return emit('string',call('slice',s,offset,size))
            if fn=='substring-after':
                arity(2); s=term(args[0],'string'); k=term(args[1],'string')
                offset=b.bind(lit(0)); result=b.bind(b.vector([]))
                loop=b.child(node('while',op('le',offset,read(s))))
                hit=loop.branch(call('slice_eq',s,offset,k))
                start=hit.bind(op('add',offset,read(k)))
                hit.set(result,call('slice',s,start,op('sub',read(s),start)))
                hit.body.append(node('break'))
                loop.set(offset,op('add',offset,lit(1)))
                return 'string',result
            if fn=='position':
                arity(0);need('#position' in env,'undefined position');return env['#position']
            if fn=='concat':
                arity(2);left=term(args[0],'string');right=term(args[1],'string')
                size=b.bind(op('add',read(left),read(right)))
                p=b.bind(op('alloc',op('add',size,lit(1))));b.write(p,lit(0),size)
                b.loop(read(left),lambda bb,i:bb.write(p,op('add',i,lit(1)),element(left,i)))
                b.loop(read(right),lambda bb,i:bb.write(p,op('add',read(left),op('add',i,lit(1))),element(right,i)))
                return 'string',p
            if fn=='map:put':
                arity(3); t,v=self.expr(args[0],env,b)
                k=quoted(args[1]); need(t in self.records and k in self.records[t],'update needs an existing field')
                fields=self.records[t]; val=term(args[2],fields[k])
                return t,b.record([val if f==k else read(v,lit(i)) for i,f in enumerate(fields)])
            if fn=='array:subarray':
                arity(3); t,v=self.expr(args[0],env,b)
                need(t.startswith('array:'),'expected array')
                start=term(args[1],'u32'); length=term(args[2],'u32')
                return emit(t,call('subarray',v,start,length))
            if fn=='array:put':
                arity(3); t,v=self.expr(args[0],env,b)
                need(t.startswith('array:'),'expected array')
                i=term(args[1],'u32'); value=term(args[2],member(t))
                b.bind(op('index',v,i))
                copy=b.bind(call('slice',v,lit(0),read(v)))
                b.write(copy,i,value)
                return t,copy
            if fn=='array:append':
                arity(2); t,v=self.expr(args[0],env,b)
                need(t.startswith('array:'),'append needs array')
                value=term(args[1],member(t)); size=b.bind(read(v))
                p=b.bind(op('alloc',op('add',size,lit(2))))
                b.write(p,lit(0),op('add',size,lit(1)))
                b.loop(size,lambda bb,i:bb.write(p,op('add',i,lit(1)),element(v,i)))
                b.write(p,op('add',size,lit(1)),value); return t,p
            if fn=='xs:integer':
                arity(1); return 'u32',term(args[0],'u32')
            raise ValueError('unsupported function '+fn)
        raise ValueError('unsupported expression '+tag)
