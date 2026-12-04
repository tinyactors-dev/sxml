"""Specialize SXML's checked expression tree to ordinary target functions.

A function's result is a vector of items. A boxed item has a kind word and
a payload. Arrays retain each member sequence. Map entries retain their key
and value sequence. This layout is private to the checked-IR backend.
"""
from .frontend import need
from .integer_types import TYPES as INTEGER_TYPES
from .string_types import TYPES as STRING_TYPES
from .ir import Block, node, lit, reg, op, call, read, element

DOCUMENT_FUNCTIONS=('csv-to-xml','json-to-xml')

INT, STR, BOOL, NODE, ARRAY, MAP, CLOSURE, QNAME = range(1,9)
WIDE, NEG, DEC, URI, UNTYPED = 9, 10, 11, 12, 13
FLOAT, DOUBLE = 14, 15
HEX, BASE64 = 16, 17
JNODE = 27  # Tags 18..26 are the XSD string restrictions.
DOC, ELEM, ATTR, TEXT, COMMENT, PI, NAMESPACE = range(7)
CODEPOINT = 'http://www.w3.org/2005/xpath-functions/collation/codepoint'
ASCII_CASE = 'http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive'
UNICODE_CASE = 'http://www.w3.org/2005/xpath-functions/collation/unicode-case-insensitive'
COLLATIONS=(CODEPOINT,ASCII_CASE,UNICODE_CASE)
ERROR_URI = 'http://www.w3.org/2005/xqt-errors'
TAGS = {'hexBinary':HEX,'base64Binary':BASE64,'float':FLOAT,'double':DOUBLE,'integer':INT,'string':STR,'boolean':BOOL,'array':ARRAY,'map':MAP,'qname':QNAME,'anyURI':URI,'untypedAtomic':UNTYPED}
KINDS = {'document':DOC,'element':ELEM,'attribute':ATTR,'text':TEXT,'comment':COMMENT,'processing_instruction':PI,'namespace':NAMESPACE}
# Portable unchecked-memory/resource errors occupy 1..5.
ERRORS = {name:i+100 for i,name in enumerate((
    'XPTY0004','XPDY0002','FORG0006','FOAY0001','XQDY0137','FOAR0001',
    'FOCH0002','XTDE1030','XTDE1035','XPDY0050','XQDY0054','FOER0000',
    'FORG0001','XQTY0024','XQDY0025','XTDE0410','XTDE0430','XTDE0700','XTDE0555','XPTY0018','XPTY0019','FOTY0014','FOTY0013','FOAR0002','FOCH0001','FORG0003','FORG0004','FORG0005','FOAY0002','XTDE0030','FORG0011','FORG0012','FOCA0003','FOCH0003','XQDY0041','XQDY0064','XQDY0072','XQDY0026','FOCA0002','FOJS0003','FOJS0005','FOAP0001','FODC0006','FOJS0001','XTTE3180','XTTE3375','XPTY0117','FOCH0005','FONS0004','XQDY0074','XQDY0096','XQDY0044','XTDE0420'))}

def field(p,i): return read(p,lit(i))
def data(p): return field(p,1)
def eq(x,y): return op('eq',x,y)
def both(x,y): return op('and',x,y)
def either(x,y): return op('not',both(op('not',x),op('not',y)))
def generic_node(k):return either(eq(k,lit(NODE)),eq(k,lit(JNODE)))
def axis_origin(k):return either(generic_node(k),either(eq(k,lit(ARRAY)),eq(k,lit(MAP))))
def binary_kind(k):return either(eq(k,lit(HEX)),eq(k,lit(BASE64)))
def floating(k):return either(eq(k,lit(FLOAT)),eq(k,lit(DOUBLE)))
def xs_string(k):return either(eq(k,lit(STR)),both(op('ge',k,lit(18)),op('le',k,lit(26))))
def string_kind(k):return either(xs_string(k),either(eq(k,lit(URI)),eq(k,lit(UNTYPED))))
def nonzero(x): return op('ne',x,lit(0))
def collection_box(b,kind,entries,is_map,annotation=None):
    fields=[kind,op('map-store',is_map,entries)]
    if b.record_annotations:fields.append(lit(0) if annotation is None else annotation)
    return b.record(fields)

def box(b,kind,val):
    if kind==MAP:return collection_box(b,lit(MAP),val,lit(1))
    fields=[lit(kind),val]
    if b.integer_annotations and kind in (INT,NEG,WIDE):fields.append(lit(0))
    return b.record(fields)
def value(b,k,v): return b.vector([box(b,k,v)])
def add1(i): return op('add',i,lit(1))
def result(b,v): b.body.append(node('return',v))
def fail(code): return op('fail',lit(ERRORS[code]))
def require(b,test,code='XPTY0004'): b.branch(op('not',test)).bind(fail(code))
def builder(b): return b.record([lit(0),lit(0),lit(0)])
def push(b,p,v): b.bind(call('push',p,v))
def finish(b,p): return b.bind(call('finish',p))
def append(b,p,s): b.loop(read(s),lambda bb,i:push(bb,p,element(s,i)))
def single(b,s):
    require(b,eq(read(s),lit(1)))
    return b.bind(element(s,lit(0)))
def typed(b,it,k):
    require(b,xs_string(read(it)) if k==STR else eq(read(it),lit(k)))
    return b.bind(data(it))
def vector_space(b,n):
    p=b.bind(op('alloc',add1(n)));b.write(p,lit(0),n);return p
def each(b,seq,body):
    b.loop(read(seq),lambda bb,i:body(bb,bb.bind(element(seq,i)),i))


class Compiler:
    def __init__(self,unit,program,lower,assets=None):
        self.unit,self.program,self.lower=unit,program,lower
        self.assets=assets
        self.document_loaders={}
        self.document_preparation={}
        self.document_choices=[]
        self.implicit_documents={}
        self.literal_maps={}
        self.alternatives={}
        self.fns={n.get('id'):n for n in unit.findall('function')}
        from .integer_ranges import candidates
        self.range_producers=candidates(self.fns.values())
        self.range_values=set()
        self.standard={(f.get('standard'),f.get('name'),int(f.get('arity'))):idx for idx,f in self.fns.items() if f.get('standard')}
        self.gs={n.get('id'):n for n in unit.findall('global')}
        self.modules=[unit,*unit.findall('module')]
        self.module=0
        self.enclosing_namespaces=()
        self.unicode_collation=any(m.get('collation')==UNICODE_CASE for m in self.modules)
        self.cs={n.get('id'):n for n in unit.findall('constant')}
        from .static_parameters import demands
        self.static_parameters=demands(self.fns)
        self.specializations={}
        self.todo=[]
        self.used=set()
        self.closures=set()
        self.native_refs={}
        self.native_types={}
        self.jcoercions={}
        self.invocations=set()
        self.flexible_calls=set()
        self.adapters={}
        self.modes=set()
        self.codecs={}
        self.operations={}
        self.kinds=set()
        self.state=reg('state')
        self.empty=self.constant_words([])
        self.empty_string=lower.constant('string','')
        self.const_cache={}
        self.known_sequences={}
        self.errors=dict(ERRORS)

    def constant_words(self,words):
        return self.lower.constant('array:u32',words)

    def struct(self,words):
        # A constant pointer to the first field (skip the vector length).
        return lit(1+int(self.constant_words(words).get('value')))

    def atomic_constant(self,kind,payload,annotation=0):
        fields=[kind,payload]
        if (kind==MAP and self.record_annotations) or (kind in (INT,WIDE,NEG) and self.integer_annotations):
            fields.append(annotation)
        return self.struct(fields)

    def integer_literal(self,v):
        if 0<=v<=0xffffffff:return self.atomic_constant(INT,v)
        return self.atomic_constant(NEG if v<0 else WIDE,int(self.string(str(abs(v))).get('value')))

    def base_integer(self,b,it):
        if not self.integer_annotations:return it
        from .integers import numeric
        out=b.bind(it);derived=b.branch(both(numeric(read(it)),field(it,2)))
        derived.set(out,derived.record([read(it),data(it),lit(0)]));return out

    def string(self,s):return self.lower.constant('string',s)
    def string_key(self,name):return self.struct([STR,int(self.string(name).get('value'))])
    def const_seq(self,n):
        def integer(v):return int(v.get('value'))
        def item(x):
            if x.tag=='integer':
                lexical=x.get('value')
                if lexical.startswith('-') or len(lexical)>10 or int(lexical)>0xffffffff:
                    k=NEG if lexical.startswith('-') else WIDE
                    v=integer(self.string(lexical.lstrip('-')))
                else:k,v=INT,int(lexical)
            elif x.tag=='calendar':
                from .calendar_values import constant
                k,v=constant(self,x)
            elif x.tag=='duration':
                from .durations import TAGS as duration_tags
                k=duration_tags[x.get('type')]
                months=self.integer_literal(int(x.get('months')))
                nanos=self.integer_literal(int(x.get('seconds'))*1000000000+int(x.get('nanos')))
                v=integer(self.struct([integer(months),integer(nanos),integer(self.string(x.get('text')))]))
            elif x.tag in ('hexBinary','base64Binary'):
                k,v=TAGS[x.tag],integer(self.constant_words(list(bytes.fromhex(x.get('hex')))))
            elif x.tag in ('float','double'):
                k,v=TAGS[x.tag],integer(self.struct([int(x.get('lo')),int(x.get('hi'))]))
            elif x.tag=='decimal':
                text=x.get('value');whole,_,frac=text.lstrip('+-').partition('.')
                frac=frac.rstrip('0')
                magnitude=(whole+frac).lstrip('0') or '0'
                negative=text.startswith('-') and magnitude!='0'
                if negative or len(magnitude)>10 or int(magnitude)>0xffffffff:
                    coeff=self.atomic_constant(NEG if negative else WIDE,integer(self.string(magnitude)))
                else:
                    coeff=self.atomic_constant(INT,int(magnitude))
                k,v=DEC,integer(self.struct([integer(coeff),len(frac)]))
            elif x.tag in ('string','anyURI','untypedAtomic'): k,v=TAGS[x.tag],integer(self.string(bytes.fromhex(x.get('hex')).decode()))
            elif x.tag in STRING_TYPES:
                k=STRING_TYPES[x.tag][0];v=integer(self.string(bytes.fromhex(x.get('hex')).decode()))
            elif x.tag=='boolean': k,v=BOOL,int(x.get('value'))
            elif x.tag=='qname':
                k,v=QNAME,integer(self.struct([integer(self.string(x.get('name'))),integer(self.string(x.get('uri'))),integer(self.string(x.get('prefix','')))]))
            elif x.tag=='named-function':
                ns=x.get('namespace');name=x.get('builtin',x.get('name'))
                need(ns in ('fn','array','map','math','xs') and name!='load-xquery-module','unavailable constant function reference')
                key=self.reference_key(ns,name,int(x.get('arity')))
                self.native_types[key]=x.get('type')
                target=self.native_refs.setdefault(key,len(self.fns)+1+len(self.native_refs))
                k,v=CLOSURE,integer(self.struct([target]))
            elif x.tag=='array': k,v=ARRAY,integer(self.constant_words([integer(self.const_seq(m)) for m in x]))
            elif x.tag=='map':
                entries=[]
                for ent in x:
                    key=item(ent[0][0]);value=self.const_seq(ent[1])
                    entries.append(integer(self.struct([integer(key),integer(value)])))
                k,v=MAP,integer(self.constant_words(entries))
            else:raise ValueError('unsupported XDM constant '+x.tag)
            annotation=INTEGER_TYPES[x.get('type')][0] if x.tag=='integer' and x.get('type') in INTEGER_TYPES else 0
            if x.tag=='map' and x.get('type','').startswith('record-type-'):
                annotation=int(x.get('type').rsplit('-',1)[1])
            return self.atomic_constant(k,v,annotation)
        seq=self.constant_words([integer(item(x)) for x in n])
        self.known_sequences[seq.get('value')]=n
        return seq

    def fn(self,id):
        need(id in self.fns,'missing semantic function '+str(id))
        if id not in self.used:
            self.used.add(id);self.todo.append((id,'proc'+id,()))
        return 'proc'+id

    def invoke(self,b,id,args,active=None):
        need(len(args)==int(self.fns[id].get('arity'))+len(self.fns[id][0]),'static call arity mismatch')
        from .static_parameters import bindings
        fixed=bindings(self,id,args)
        if fixed:
            variants=self.specializations.setdefault(id,{})
            if fixed not in variants:
                symbol='proc'+id+'bound'+str(len(variants))
                variants[fixed]=symbol
                self.todo.append((id,symbol,fixed))
            symbol=variants[fixed]
            configured=dict(fixed)
            args=[arg for i,arg in enumerate(args) if i not in configured]
        else:symbol=self.fn(id)
        return b.bind(call(symbol,self.state,active if active is not None else reg('active'),*args))

    def error_number(self,name,uri=ERROR_URI):
        name=name if uri==ERROR_URI else 'Q{'+uri+'}'+name
        if name not in self.errors:self.errors[name]=max(self.errors.values())+1
        return lit(self.errors[name])

    def helper(self,name,params):
        f=node('function',name=name,params=' '.join(params));self.program.append(f)
        return Block(f,integer_annotations=self.integer_annotations,record_annotations=self.record_annotations)

    def truth(self,b,s):
        return b.bind(call('truth',s))

    def helpers(self):
        b=self.helper('atomizeSeq',['s']);s=reg('s')
        changed=b.bind(lit(0))
        def probe(bb,it,i):
            k=read(it);hit=bb.branch(either(generic_node(k),either(eq(k,lit(ARRAY)),either(eq(k,lit(MAP)),eq(k,lit(CLOSURE))))))
            hit.set(changed,lit(1));hit.body.append(node('break'))
        each(b,s,probe);result(b.branch(op('not',changed)),s)
        buf=builder(b)
        def atomize(bb,it,i):
            k=read(it);arr=bb.branch(eq(k,lit(ARRAY)))
            each(arr,data(it),lambda inner,member,j:append(inner,buf,inner.bind(call('atomizeSeq',member))))
            rest=arr.child(node('else'));jn=rest.branch(eq(k,lit(JNODE)))
            append(jn,buf,jn.bind(call('atomizeSeq',field(data(it),5))))
            atom=jn.child(node('else'));require(atom,both(op('ne',k,lit(MAP)),op('ne',k,lit(CLOSURE))),'FOTY0013')
            nd=atom.branch(eq(k,lit(NODE)));p=nd.bind(data(it));ann=nd.bind(lit(UNTYPED))
            nd.branch(op('ge',read(p),lit(COMMENT))).set(ann,lit(STR))
            nd.set(it,nd.record([ann,field(p,6)]));push(atom,buf,it)
        each(b,s,atomize);result(b,finish(b,buf))
        b=self.helper('truth',['s']);s=reg('s')
        result(b.branch(op('not',read(s))),lit(0))
        it=b.bind(element(s,lit(0)));k=b.bind(read(it));v=b.bind(data(it))
        result(b.branch(generic_node(k)),lit(1))
        require(b,eq(read(s),lit(1)),'FORG0006')
        result(b.branch(either(eq(k,lit(WIDE)),eq(k,lit(NEG)))),lit(1))
        dec=b.branch(eq(k,lit(DEC)));coeff=dec.bind(read(v))
        result(dec,either(op('ne',read(coeff),lit(INT)),nonzero(data(coeff))))
        if self.floats:
            cl=b.branch(floating(k));result(cl,op('not',op('mod',op('fp-calc',lit(0),lit(9),v,lit(0)),lit(2))))
        result(b.branch(string_kind(k)),nonzero(read(v)))
        result(b.branch(either(eq(k,lit(INT)),eq(k,lit(BOOL)))),nonzero(v))
        result(b,fail('FORG0006'))

        b=self.helper('strCompare',['s','t']);s,t=reg('s'),reg('t')
        ns,nt=b.bind(read(s)),b.bind(read(t))
        common=b.bind(ns);b.branch(op('lt',nt,ns)).set(common,nt)
        order=b.bind(op('compare-words',s,t,common))
        result(b.branch(op('ne',order,lit(1))),order)
        result(b,op('add',op('ge',ns,nt),op('gt',ns,nt)))

        b=self.helper('normalize',['s']);s=reg('s');p=vector_space(b,read(s))
        n=b.bind(lit(0));space=b.bind(lit(0))
        def char(bb,ch,i):
            ws=either(eq(ch,lit(32)),both(op('ge',ch,lit(9)),op('le',ch,lit(10))))
            yes=bb.branch(either(ws,eq(ch,lit(13))));yes.set(space,nonzero(n))
            other=yes.child(node('else'));sep=other.branch(space)
            sep.set(n,add1(n));sep.write(p,n,lit(32));sep.set(space,lit(0))
            other.set(n,add1(n));other.write(p,n,ch)
        each(b,s,char);b.write(p,lit(0),n);result(b,p)

        b=self.helper('intText',['n']);n=reg('n');p=vector_space(b,lit(10));length=b.bind(lit(0))
        loop=b.child(node('while',lit(1)));loop.set(length,add1(length))
        loop.write(p,op('sub',lit(11),length),op('add',lit(48),op('mod',n,lit(10))))
        loop.set(n,op('div',n,lit(10)));loop.branch(op('not',n)).body.append(node('break'))
        result(b,call('slice',p,op('sub',lit(10),length),length))

        b=self.helper('itemText',['it']);it=reg('it');k=b.bind(read(it));v=b.bind(data(it))
        if self.calendars:
            from .calendar_values import calendar_kind, compatible as calendar_compatible, has_zone
            result(b.branch(calendar_kind(k)),field(v,6))
        if self.durations:
            from .durations import duration_kind
            result(b.branch(duration_kind(k)),field(v,2))
        if self.binary_atoms:
            result(b.branch(eq(k,lit(HEX))),call('formatHex',v))
            result(b.branch(eq(k,lit(BASE64))),call('formatBase64',v))
        jn=b.branch(eq(k,lit(JNODE)));jvalue=jn.bind(field(v,5))
        result(jn.branch(op('not',read(jvalue))),self.empty_string)
        result(jn,call('itemText',single(jn,jvalue)))
        result(b.branch(string_kind(k)),v)
        result(b.branch(eq(k,lit(NODE))),field(v,6))
        result(b.branch(eq(k,lit(INT))),call('intText',v))
        result(b.branch(eq(k,lit(WIDE))),v)
        result(b.branch(eq(k,lit(DEC))),call('decimalText',v))
        if self.floats:result(b.branch(floating(k)),op('fp-text',eq(k,lit(FLOAT)),v,lit(0)))
        neg=b.branch(eq(k,lit(NEG)));text=vector_space(neg,add1(read(v)));neg.write(text,lit(1),lit(45))
        each(neg,v,lambda bb,ch,i:bb.write(text,add1(add1(i)),ch));result(neg,text)
        boolean=b.branch(eq(k,lit(BOOL)))
        result(boolean.branch(v),self.string('true'));result(boolean,self.string('false'))
        q=b.branch(eq(k,lit(QNAME)));prefix=field(v,2)
        result(q.branch(op('not',read(prefix))),read(v))
        chars=builder(q);append(q,chars,prefix);push(q,chars,lit(58));append(q,chars,read(v));result(q,finish(q,chars))
        result(b,fail('FOTY0014'))

        b=self.helper('atomicCmp',['a','b']);a,c=reg('a'),reg('b')
        ka,kc=b.bind(read(a)),b.bind(read(c))
        va,vc=b.bind(data(a)),b.bind(data(c))
        # In this ABI node string values are untyped. Both untyped values
        # and comparisons to strings use codepoint order.
        for k,v,it in ((ka,va,a),(kc,vc,c)):
            nd=b.branch(eq(k,lit(NODE)));nd.set(v,field(v,6));nd.set(k,lit(STR))
        from .integers import numeric
        from .decimals import number_kind
        result(b.branch(both(number_kind(ka),number_kind(kc))),call('numberOp',lit(6),a,c))
        if self.calendars:
            pair=b.branch(both(calendar_kind(ka),calendar_kind(kc)))
            require(pair,calendar_compatible(ka,kc))
            result(pair,call('integerOrder',field(va,5),field(vc,5)))
        if self.durations:
            pair=b.branch(both(duration_kind(ka),duration_kind(kc)))
            months=pair.bind(call('integerOrder',read(va),read(vc)))
            result(pair.branch(op('ne',months,lit(1))),months)
            result(pair,call('integerOrder',data(va),data(vc)))
        if self.binary_atoms:result(b.branch(both(binary_kind(ka),binary_kind(kc))),call('strCompare',va,vc))
        result(b.branch(both(string_kind(ka),string_kind(kc))),call('strCompare',va,vc))
        require(b,eq(ka,kc))
        require(b,either(eq(ka,lit(INT)),eq(ka,lit(BOOL))))
        result(b,op('add',op('ge',va,vc),op('gt',va,vc)))

        b=self.helper('asciiFold',['text']);text=reg('text');out=b.bind(text)
        def fold(bb,ch,i):
            upper=bb.branch(both(op('ge',ch,lit(65)),op('le',ch,lit(90))))
            upper.branch(eq(out,text)).set(out,call('slice',text,lit(0),read(text)))
            upper.write(out,add1(i),op('add',ch,lit(32)))
        each(b,text,fold);result(b,out)
        b=self.helper('collatedCmp',['a','b','ascii']);a,c=reg('a'),reg('b')
        strings=b.branch(both(reg('ascii'),both(string_kind(read(a)),string_kind(read(c)))))
        x=strings.bind(call('foldForCollation',data(a),reg('ascii')));y=strings.bind(call('foldForCollation',data(c),reg('ascii')))
        result(strings,call('strCompare',x,y));result(b,call('atomicCmp',a,c))
        b=self.helper('compareAtomic',['a','b','mode']);a,c=reg('a'),reg('b')
        if self.floats:
            from .floats import nan
            nums=b.branch(both(number_kind(read(a)),number_kind(read(c))))
            left_nan=nums.branch(nan(a));result(left_nan,nan(c))
            result(nums.branch(nan(c)),lit(2))
        q=b.branch(both(eq(read(a),lit(QNAME)),eq(read(c),lit(QNAME))))
        uri_order=q.bind(call('strCompare',data(data(a)),data(data(c))))
        result(q.branch(op('ne',uri_order,lit(1))),uri_order)
        result(q,call('strCompare',read(data(a)),read(data(c))))
        result(b,call('collatedCmp',a,c,reg('mode')))
        b=self.helper('sameAtomic',['a','b','ascii']);a,c=reg('a'),reg('b')
        result(b.branch(both(eq(read(a),lit(INT)),eq(read(c),lit(INT)))),eq(data(a),data(c)))
        q=b.branch(both(eq(read(a),lit(QNAME)),eq(read(c),lit(QNAME))))
        result(q,both(call('string_eq',read(data(a)),read(data(c))),call('string_eq',data(data(a)),data(data(c)))))
        if self.binary_atoms:result(b.branch(both(binary_kind(read(a)),binary_kind(read(c)))),call('string_eq',data(a),data(c)))
        if self.durations:
            from .durations import equal
            result(b.branch(both(duration_kind(read(a)),duration_kind(read(c)))),equal(a,c))
        if self.calendars:
            pair=b.branch(both(calendar_kind(read(a)),calendar_kind(read(c))))
            result(pair,both(calendar_compatible(read(a),read(c)),eq(call('integerOrder',field(data(a),5),field(data(c),5)),lit(1))))
        compatible=either(eq(read(a),read(c)),either(both(string_kind(read(a)),string_kind(read(c))),both(number_kind(read(a)),number_kind(read(c)))))
        result(b.branch(compatible),eq(call('compareAtomic',a,c,reg('ascii')),lit(1)));result(b,lit(0))

        b=self.helper('sameMapKey',['a','b','mode']);a,c=reg('a'),reg('b')
        if self.calendars:
            pair=b.branch(both(calendar_kind(read(a)),calendar_kind(read(c))))
            result(pair.branch(op('ne',has_zone(self,a),has_zone(self,c))),lit(0))
        result(b,call('sameAtomic',a,c,reg('mode')))

        b=self.helper('mapSlot',['pairs','key']);pairs,key=reg('pairs'),reg('key')
        def check(bb,entry,i):
            old=bb.bind(read(entry))
            result(bb.branch(call('sameMapKey',old,key,lit(0))),add1(i))
        each(b,pairs,check);result(b,lit(0))

        b=self.helper('lookupOne',['it','key','strict']);it,key=reg('it'),reg('key')
        from .collection_ops import index_word
        arr=b.branch(eq(read(it),lit(ARRAY)));index=index_word(arr,key);entries=data(it)
        require(arr,both(nonzero(index),op('le',index,read(entries))),'FOAY0001');result(arr,read(entries,index))
        typed(b,it,MAP);slot=b.bind(call('mapSlot',entries,key))
        result(b.branch(slot),data(read(entries,slot)))
        if self.record_annotations:require(b,op('not',both(nonzero(field(it,2)),reg('strict'))))
        result(b,self.empty)

        b=self.helper('contentItems',['buf','seq'])
        def flatten(bb,it,i):
            arr=bb.branch(eq(read(it),lit(ARRAY)))
            each(arr,data(it),lambda cc,member,j:cc.bind(call('contentItems',reg('buf'),member)))
            other=arr.child(node('else'))
            doc=other.branch(both(eq(read(it),lit(NODE)),eq(read(data(it)),lit(DOC))))
            def child(cc,c,j):
                push(cc.branch(eq(field(data(c),2),it)),reg('buf'),c)
            each(doc,read(field(data(it),7)),child)
            push(doc.child(node('else')),reg('buf'),it)
        each(b,reg('seq'),flatten);result(b,reg('buf'))

    def global_value(self,b,id):
        g=self.gs[id];cell=b.bind(op('add',self.state,lit(int(id))))
        unset=b.branch(eq(read(cell),lit(0)))
        if id in self.static_values:
            raw=self.const_seq(self.static_values[id])
            coerce=node('coerce',type=g.get('type'),occurrence=g.get('occurrence'))
            unset.write(cell,lit(0),self.type_test(coerce,unset,raw))
        elif g.get('initializer')!='0' and id not in self.input_ids and id not in self.folded_ids:
            unset.write(cell,lit(0),lit(1))
            out=self.invoke(unset,g.get('initializer'),[])
            unset.write(cell,lit(0),out)
        else:unset.bind(fail('XPDY0002'))
        require(b,op('ne',read(cell),lit(1)),'XQDY0054')
        return b.bind(read(cell))

    def atom(self,n,env,b):
        id=n.get('id')
        if n.tag=='slot':
            if id not in env:return b.bind(fail('XPDY0002'))
            s=env[id]
            if s in self.range_values:
                from .integer_ranges import materialize
                return self.operation(b,('materialize-range',),[s],lambda bb,r:materialize(self,bb,r))
            require(b,nonzero(s),'XPDY0002');return s
        if n.tag=='global-ref':return self.global_value(b,id)
        if n.tag=='const':
            key=(id,self.default_collation(),self.module,self.enclosing_namespaces)
            if key not in self.const_cache:self.const_cache[key]=self.const_seq(self.cs[id])
            return self.const_cache[key]
        raise ValueError('expected resolved operand, got '+n.tag)

    def focus(self,n,env,b,it,i,length):
        local=dict(env)
        if n.get('item','0')!='0':local[n.get('item')]=b.vector([it])
        if n.get('position','0')!='0':local[n.get('position')]=value(b,INT,add1(i))
        if n.get('size','0')!='0':local[n.get('size')]=value(b,INT,length)
        return local

    def operation(self,b,key,args,lower):
        # One normal target function per distinct semantic operation. This
        # keeps large applications linear in their call sites and lets the
        # native compiler or the JS engine inline small operations itself.
        if key not in self.operations:
            name='operation'+str(len(self.operations));self.operations[key]=name
            names=['a'+str(i) for i in range(len(args))]
            fn=self.helper(name,['state',*names])
            result(fn,lower(fn,*map(reg,names)))
        return b.bind(call(self.operations[key],self.state,*args))

    def gather(self,b,seq,keys):
        if self.jnodes:
            if self.program.find("function[@name='jLookupOrigins']") is None:
                fn=self.helper('jLookupOrigins',['items']);items=reg('items')
                found=fn.bind(lit(0))
                def probe(bb,it,i):
                    hit=bb.branch(eq(read(it),lit(JNODE)));hit.set(found,lit(1));hit.body.append(node('break'))
                each(fn,items,probe);result(fn.branch(op('not',found)),items)
                out=builder(fn)
                def expand(bb,it,i):
                    jn=bb.branch(eq(read(it),lit(JNODE)));append(jn,out,field(data(it),5))
                    push(jn.child(node('else')),out,it)
                each(fn,items,expand);result(fn,finish(fn,out))
            seq=b.bind(call('jLookupOrigins',seq))
        if keys is not None:keys=b.bind(call('atomizeSeq',keys))
        if keys is not None:
            fast=b.branch(both(eq(read(seq),lit(1)),eq(read(keys),lit(1))))
            result(fast,call('lookupOne',element(seq,lit(0)),element(keys,lit(0)),lit(1)))
        p=builder(b)
        each(b,seq,lambda bb,it,i:self.lookup(bb,p,it,keys))
        return finish(b,p)

    def expr(self,n,env,b):
        try:
            if not self.location_slot or not int(n.get('line',0)) or n.tag in ('atom','let','sequence'):
                return self.instruction(n,env,b)
            module=self.modules[int(n.get('module',0)) or self.module]
            where=self.struct([int(self.string(module.get('source','')).get('value')),int(n.get('line')),int(n.get('column',0))])
            saved=b.bind(field(self.state,self.location_slot))
            b.write(self.state,lit(self.location_slot),where)
            answer=self.instruction(n,env,b)
            if answer.tag not in ('literal','register'):answer=b.bind(answer)
            b.write(self.state,lit(self.location_slot),saved)
            return answer
        except ValueError as exc:
            if str(exc).startswith('line '):raise
            raise ValueError(f'line {n.get("line")}, column {n.get("column")}, {n.tag}: {exc}') from exc

    def bind_local(self,n,env,b):
        from .integer_ranges import alias
        local=dict(env)
        source=env.get(alias(n[0]))
        bound=source if source in self.range_values else self.expr(n[0],env,b)
        if n[0] in self.range_producers:self.range_values.add(bound)
        local[n.get('slot')]=bound
        return local

    def instruction(self,n,env,b):
        tag=n.tag;self.kinds.add(tag)
        def a(i):return self.atom(n[i],env,b)
        if tag=='atom':return a(0)
        if tag=='global_read':
            self.global_value(b,n.get('global'));return self.expr(n[0],env,b)
        if tag=='let':
            return self.expr(n[1],self.bind_local(n,env,b),b)
        if tag=='sequence':
            if not len(n):return self.empty
            from .static_strings import sequence
            operands=[self.atom(x,env,b) for x in n]
            closed=sequence(self,operands)
            if closed is not None:return closed
            out=builder(b)
            for operand in operands:append(b,out,operand)
            return finish(b,out)
        if tag=='conditional':
            out=b.bind(lit(0));yes=b.branch(self.truth(b,a(0)))
            left=self.expr(n[1],env,yes);yes.set(out,left)
            no=yes.child(node('else'));right=self.expr(n[2],env,no);no.set(out,right)
            from .finite_values import join
            join(self,out,left,right)
            return out
        if tag in ('map','filter','quantified'):
            seq=a(0);out=builder(b) if tag!='quantified' else b.bind(lit(int(n.get('every'))))
            def body(bb,it,i):
                if tag=='quantified':
                    local=dict(env);local[n.get('slot')]=bb.vector([it])
                    test=self.truth(bb,self.expr(n[1],local,bb));hit=bb.branch(op('ne',test,out))
                    hit.set(out,test);hit.body.append(node('break'));return
                path=tag=='map' and int(n.get('flags')) & 2
                selector=False
                if path:
                    from .jnodes import navigational,register,select
                    register(self)
                    require(bb,axis_origin(read(it)))
                    implicit=bb.branch(either(eq(read(it),lit(MAP)),eq(read(it),lit(ARRAY))))
                    implicit.set(it,call('jRoot',implicit.vector([it])))
                    selector=not navigational(n[1],n.get('item'))
                    if selector and any(n.get(key)!='0' for key in ('item','position','size')):
                        bb.branch(eq(read(it),lit(JNODE))).bind(fail('XPDY0002'))
                local=self.focus(n,env,bb,it,i,read(seq))
                s=self.expr(n[1],local,bb)
                if tag=='map':
                    if selector:
                        projected=bb.bind(s);jn=bb.branch(eq(read(it),lit(JNODE)))
                        jn.set(projected,select(self,jn,it,s));s=projected
                    append(bb,out,s)
                else:
                    keep=bb.bind(lit(0))
                    from .decimals import number_kind as is_integer
                    numeric=bb.branch(both(eq(read(s),lit(1)),is_integer(read(element(s,lit(0))))))
                    numeric.set(keep,eq(call('numberOp',lit(6),element(s,lit(0)),box(numeric,INT,add1(i))),lit(1)))
                    other=numeric.child(node('else'));other.set(keep,self.truth(other,s))
                    push(bb.branch(keep),out,it)
            each(b,seq,body)
            if tag=='map' and int(n.get('flags'))&1:
                bb=b.branch(op('not',read(seq)));local=dict(env)
                for key in ('item','position','size'):
                    if n.get(key)!='0':local[n.get(key)]=self.empty if key=='item' else value(bb,INT,lit(0))
                append(bb,out,self.expr(n[1],local,bb))
            if tag=='quantified':return value(b,BOOL,out)
            selected=finish(b,out)
            if tag=='filter':
                from .finite_values import join
                join(self,selected,seq,self.empty)
            return selected
        attributes=tuple(sorted((k,v) for k,v in n.attrib.items() if k not in ('line','column')))
        if tag=='step':
            return self.operation(b,(tag,attributes),[a(0)],lambda bb,s:self.step(n,bb,single(bb,s)))
        if tag=='document_order':
            return self.operation(b,(tag,),[a(0)],self.ordered)
        if tag=='coerce' and n.get('type')=='qname' and int(n.get('occurrence'))&2:
            v=a(0);known=self.known_sequences.get(v.get('value'))
            if known is not None and len(known)==1 and known[0].tag=='qname':return v
        if tag in ('instance_of','treat','coerce'):
            seq=a(0)
            if seq.tag=='literal' and seq.get('value')==self.empty.get('value') and int(n.get('occurrence')) & 1:
                return value(b,BOOL,lit(1)) if tag=='instance_of' else self.empty
            if tag=='coerce':
                if n.get('type')=='map' and int(n.get('occurrence'))&2 and seq in self.literal_maps:return seq
                from .static_strings import coerce,known
                items=known(self,seq)
                if n.get('type')=='map' and items is not None and any(x.tag!='map' for x in items):
                    b.bind(fail('XPTY0004'))
                    return self.empty
                if seq in self.alternatives and all(coerce(self,n,lit(ptr)) is not None for ptr in self.alternatives[seq]):
                    return seq
                unchanged=coerce(self,n,seq)
                if unchanged is not None:return unchanged
                if seq.tag=='literal' and seq.get('value')==self.empty.get('value'):
                    b.bind(fail('XPTY0004'))
                    return self.empty
            return self.operation(b,(tag,attributes),[seq],lambda bb,s:self.type_test(n,bb,s))
        if tag=='cast' and n.find('precomputed') is not None:return self.const_seq(n.find('precomputed'))
        if tag in ('cast','castable') and n.get('type')=='qname':
            from .lexical_qnames import scope,lower
            return lower(self,b,a(0),scope(self,n),test=tag=='castable',optional=n.get('optional')=='1')
        if tag in ('cast','castable'):
            operand=a(0)
            if tag=='cast' and n.get('type') in ('hexBinary','base64Binary'):
                from .binary_atoms import closed_cast
                fixed=closed_cast(self,b,n.get('type'),operand)
                if fixed is not None:return fixed
            if tag=='cast' and n.get('type')=='string':
                from .static_strings import known, string, TEXT
                items=known(self,operand)
                if items is not None and len(items)==1 and items[0].tag in TEXT:
                    return string(self,bytes.fromhex(items[0].get('hex')).decode())
            from .composite_cast import handles, lower
            if handles(n.get('type')):
                from .lexical_qnames import scope
                return lower(self,b,operand,n,scope(self,n))
            return self.operation(b,(tag,attributes),[operand],lambda bb,s:self.cast(n,bb,s))
        if tag=='unary':
            s=b.bind(call('atomizeSeq',a(0)));out=b.bind(self.empty);yes=b.branch(read(s));it=single(yes,s)
            from .decimals import number_kind
            if self.untyped:it=self.promote_untyped(yes,it)
            require(yes,number_kind(read(it)))
            if n.get('op')=='plus':yes.set(out,yes.vector([self.base_integer(yes,it)]))
            else:
                v=yes.bind(it)
                if self.floats:
                    fp=yes.branch(floating(read(it)));fp.set(v,fp.record([read(it),op('fp-calc',eq(read(it),lit(FLOAT)),lit(7),data(it),lit(0))]))
                    exact=fp.child(node('else'))
                else:exact=yes
                exact.set(v,call('numberOp',lit(1),box(exact,INT,lit(0)),it))
                yes.set(out,yes.vector([v]))
            return out
        if tag=='binary':
            name=n.get('op')
            if n in self.range_producers:
                from .integer_ranges import make
                return self.operation(b,('range-descriptor',),[a(0),a(1)],lambda bb,x,y:make(self,bb,x,y))
            divisor=None
            if name in ('integer_divide','modulo') and n[1].tag=='const':
                const=self.cs[n[1].get('id')]
                if len(const)==1 and const[0].tag=='integer' and len(const[0].get('value'))<=10:
                    d=int(const[0].get('value'))
                    if 0<d<=0xffffffff and d & (d-1)==0:
                        divisor=d
            def lower(bb,s,t):
                if divisor is not None:
                    small=bb.branch(both(eq(read(s),lit(1)),eq(read(element(s,lit(0))),lit(INT))))
                    word_op='div' if name=='integer_divide' else 'mod'
                    result(small,value(small,INT,op(word_op,data(element(s,lit(0))),lit(divisor))))
                return self.binary(name,bb,s,t,self.default_collation(n))
            operands=[a(0),a(1)]
            if name=='concatenate':
                from .static_strings import fold
                joined=fold(self,'concat',operands)
                if joined is not None:return joined
            return self.operation(b,(tag,name,divisor,self.default_collation(n)),operands,lower)
        if tag=='sort':return self.sort(n,env,b,a(0))
        if tag=='array_constructor':
            if n.get('form')=='square': members=b.vector([a(i) for i in range(len(n))])
            else:
                p=builder(b);each(b,a(0),lambda bb,it,i:push(bb,p,bb.vector([it])));members=finish(b,p)
            return value(b,ARRAY,members)
        if tag=='map_constructor':
            keys=[self.cs[x.get('id')] if x.tag=='const' else None for x in n[::2]]
            if all(k is not None and len(k)==1 and k[0].tag=='string' for k in keys) and all(x.tag!='absent' for x in n[1::2]):
                if len({k[0].get('hex') for k in keys})!=len(keys):return b.bind(fail('XQDY0137'))
                values=[a(i) for i in range(1,len(n),2)]
                pairs=b.vector([b.record([element(a(i*2),lit(0)),v]) for i,v in enumerate(values)])
                bound=value(b,MAP,pairs)
                if self.needs_document_options:
                    from .document_reads import map_literal
                    closed=map_literal(self,keys,values)
                    if closed is not None:self.literal_maps[bound]=closed
                return bound
            from .map_constructor import construct
            return construct(self,n,env,b)
        if tag=='lookup':
            seq=a(0);keys=None if n[1].tag=='absent' else a(1)
            if keys is None:return self.operation(b,(tag,'wildcard'),[seq],lambda bb,s:self.gather(bb,s,None))
            return self.operation(b,(tag,'keys'),[seq,keys],self.gather)
        if tag=='static_call':
            from .finite_values import split
            if self.alternatives:
                specialized=split(self,n,env,b)
                if specialized is not None:return specialized
            from .resources import TEXT_READS
            if 'function' in n.attrib:return self.invoke(b,n.get('function'),[a(i) for i in range(len(n))])
            if self.range_values:
                from .integer_ranges import consume
                compact=consume(self,n,env,b)
                if compact is not None:return compact
            ns,name=n.get('namespace'),n.get('builtin',n.get('name'))
            if (ns,name)==('xslt-private','evaluate'):
                raise ValueError('xsl:evaluate: dynamic evaluation is unsupported for compiled applications')
            if ns=='fn' and name=='function-lookup' and n.find('lookup') is not None:
                resolved=n.find('lookup')
                if resolved.get('missing'):return self.empty
                declared=resolved.get('function')
                if declared:
                    self.closures.add(declared);self.fn(declared)
                    return value(b,CLOSURE,self.struct([int(declared)]))
                namespace=resolved.get('namespace');local=resolved.get('builtin',resolved.get('name'))
                need(namespace in ('fn','xs','array','map','math') and local!='load-xquery-module',
                     'unsupported target for static function lookup')
                key=self.reference_key(namespace,local,int(resolved.get('arity')),n)
                self.native_types[key]=resolved.get('type')
                target=self.native_refs.setdefault(key,len(self.fns)+1+len(self.native_refs))
                return value(b,CLOSURE,self.struct([target]))
            if ns=='fn' and name=='function-lookup' and len(n)>=2:
                q=self.known_sequences.get(a(0).get('value'));ar=self.known_sequences.get(a(1).get('value'))
                if (q is not None and len(q)==1 and q[0].tag=='qname' and
                    q[0].get('uri')=='http://www.w3.org/2005/xpath-functions/math' and
                    ar is not None and len(ar)==1 and ar[0].tag=='integer'):
                    from .math_functions import SIGNATURE
                    local=q[0].get('name');count=int(ar[0].get('value'))
                    if SIGNATURE.get(local)!=count:return self.empty
                    key=('math',local,count,self.default_collation(n))
                    target=self.native_refs.setdefault(key,len(self.fns)+1+len(self.native_refs))
                    return value(b,CLOSURE,self.struct([target]))
            from .lexical_qnames import SENSITIVE,scope,lower
            if ns=='fn' and name in ('system-property','system-properties','available-system-properties'):
                context=self.reference_key(ns,name,len(n),n)[3]
                return self.builtin(ns,name,[a(i) for i in range(len(n))],b,context)
            if (ns,name) in SENSITIVE and len(n)==1:
                return lower(self,b,a(0),scope(self,n),parse=ns=='fn')
            if (ns,name)==('fn','static-base-uri') and len(n)==0:
                return self.static_base_value(b,self.static_base(n))
            if ns=='fn' and name in ('resolve-uri',*DOCUMENT_FUNCTIONS):
                return self.builtin(ns,name,[a(i) for i in range(len(n))],b,self.static_base(n))
            if ns=='closure-private' and name=='run-time-closure' and len(n)==1 and n[0].tag=='const':
                constant=self.cs[n[0].get('id')]
                if len(constant)==1 and constant[0].tag=='named-function':
                    ref=constant[0];pair=(ref.get('namespace'),ref.get('builtin',ref.get('name')))
                    if pair in SENSITIVE or pair[0]=='fn' and pair[1] in ('static-base-uri','resolve-uri','doc','doc-available',*DOCUMENT_FUNCTIONS,*TEXT_READS):
                        key=self.reference_key(*pair,int(ref.get('arity')),n)
                        self.native_types[key]=ref.get('type')
                        target=self.native_refs.setdefault(key,len(self.fns)+1+len(self.native_refs))
                        return value(b,CLOSURE,self.struct([target]))
            args=[a(i) for i in range(len(n))]
            if ns=='fn' and name in ('codepoints-to-string','concat','string-join'):
                from .static_strings import fold
                folded=fold(self,name,args)
                if folded is not None:return folded
            if (ns,name,len(args)) in self.standard:
                return self.builtin(ns,name,args,b,self.default_collation(n))
            if ns=='fn' and name in ('doc','doc-available'):
                from .document_reads import lower as document_read
                return document_read(self,b,name,args,self.static_base(n))
            if ns=='fn' and name in ('true','false') and not args:
                return self.const_seq(node('constant',node('boolean',value=int(name=='true'))))
            if ns=='fn' and name in (*TEXT_READS,'json-doc'):
                from .resources import specialize
                embedded=specialize(self,b,n,name,args)
                if embedded is not None:return embedded
                if name in TEXT_READS:
                    return self.builtin(ns,name,args,b,self.static_base(n))
            if ns=='fn' and name in ('parse-xml','parse-xml-fragment') and len(args) in (1,2):
                from .static_documents import specialize
                doc=specialize(self,b,name,args,self.static_base(n))
                if doc is not None:return doc
            if ns=='fn' and name=='op' and len(args)==1:
                known=self.known_sequences.get(args[0].get('value'))
                if known is not None and len(known)==1 and known[0].tag=='string':
                    from .operators import reference
                    return reference(self,b,bytes.fromhex(known[0].get('hex')).decode(),self.default_collation(n))
            if ns=='fn' and name=='deep-equal' and len(args)==3:
                # XPath 4 also accepts a map of comparison options here.
                # A known collation can use the existing scalar comparison mode.
                literal=self.known_sequences.get(args[2].get('value'))
                if literal is not None and (len(literal)==0 or len(literal)==1 and literal[0].tag=='string'):
                    from .deep_equal import compare
                    default=self.default_collation(n)
                    return self.operation(b,('deep-equal-collation',default),args,
                                          lambda bb,*ss:compare(self,ns,ss,bb,default))
            if ns=='xslt-private' and (name.startswith('accumulator-') or name=='scoped-source-documents'):
                from . import stylesheet_accumulators as accum
                if name=='accumulator-name':
                    from .stylesheet_keys import key_name
                    return key_name(self,b,args[0],scope(self,n,stylesheet=True),'XTDE3340')
                if name=='accumulator-values':
                    return self.operation(b,(ns,name),[*args,reg('active')],lambda bb,*ss:accum.values(self,bb,*ss))
                if name=='accumulator-streamed':
                    # The application ABI supplies grounded trees.
                    return self.empty
                return self.operation(b,(ns,name),args,lambda bb,*ss:accum.lower(self,bb,name,*ss))
            if ns=='xslt-private' and name in ('key-name','key-index','key-normalize'):
                from . import stylesheet_keys
                if name=='key-name':
                    return stylesheet_keys.key_name(self,b,args[0],scope(self,n,stylesheet=True))
                if name=='key-index':
                    return self.operation(b,(ns,name),[*args,reg('active')],
                                          lambda bb,*ss:stylesheet_keys.index(self,bb,*ss))
                return self.operation(b,(ns,name),args,lambda bb,*ss:stylesheet_keys.normalize(self,bb,*ss))
            if (ns,name)==('fn','regex') and len(args) in (1,2):
                from .regex_records import compile_record
                record=compile_record(self,b,args)
                if record is not None:return record
            if (ns,name)==('xslt-private','analyze-segments') or ns=='fn' and (name in ('matches','tokenize','matching-segments','analyze-string') and len(args) in (2,3) or name=='replace' and len(args) in (3,4)):
                from .regex_ops import specialize
                specialized=specialize(self,b,name,args)
                if specialized is not None:return specialized
            if ns=='closure-private' and name=='run-time-closure':
                source=self.cs.get(n[0].get('id')) if n[0].tag=='const' else None
                need(source is not None and len(source)==1 and source[0].tag=='named-function',
                     'unsupported run-time closure capture')
                # The checked function item already includes its lexical collation.
                # Focus-dependent zero-argument functions need their own capture rule.
                return args[0]
            from .traversal import NAMES
            from .subsequence_search import NAMES as subsequences
            if (ns=='fn' and (name in subsequences or name in ('highest','lowest') or name=='apply' or name=='json-to-xml' or name=='parse-json' and len(args)==2)) or name in NAMES.get(ns,()) or (ns in ('fn','array') and name in ('sort','sort-by','sort-with')) or (ns=='map' and name in ('merge','build')):
                return self.builtin(ns,name,args,b,self.default_collation(n))
            default=self.default_collation(n)
            return self.operation(b,('builtin',ns,name,len(args),default),args,lambda bb,*ss:self.builtin(ns,name,ss,bb,default))
        if tag in ('function_definition','function_reference'):
            id=n.get('function')
            if id is None:
                key=self.reference_key(n.get('namespace'),n.get('builtin',n.get('name')),int(n.get('arity')),n)
                self.native_types[key]=n.get('type')
                need(key[1] and key[1]!='load-xquery-module','unavailable function reference or dynamic evaluation')
                target=self.native_refs.setdefault(key,len(self.fns)+1+len(self.native_refs))
                closure=b.record([lit(target)])
            else:
                self.closures.add(id);self.fn(id)
                captures=[self.atom(x,env,b) for x in self.fns[id][0]]
                closure=b.record([lit(int(id)),*captures])
            return value(b,CLOSURE,closure)
        if tag=='dynamic_call':
            args=[a(i) for i in range(1,len(n))]
            arity=len(args);self.invocations.add(arity)
            function=a(0)
            if self.jnodes:
                from .jnodes import unwrap
                function=unwrap(self,b,function,'function')
            return b.bind(call('invoke'+str(arity),self.state,reg('active'),single(b,function),*args))
        if tag=='shallow_copy':
            from .shallow_copy import lower
            return lower(self,n,env,b)
        if tag=='namespace_constructor':
            from .namespaces import construct
            return self.operation(b,('namespace-constructor',),[a(0),a(1)],lambda block,x,y:construct(self,block,x,y))
        if tag in ('comment_constructor','processing_instruction_constructor'):
            from .leaf_nodes import construct
            return construct(self,n,env,b)
        if tag in ('element_constructor','attribute_constructor','text_constructor','document_constructor'):
            return self.construct(n,env,b)
        if tag=='raise':
            if self.error_slot:
                name=node('qname',name=n.get('code'),uri=n.get('uri',ERROR_URI),prefix=n.get('prefix',''))
                desc=n.get('description','').encode()
                message=self.const_seq(node('constant',node('string',hex=desc.hex()))) if desc else self.empty
                record=b.record([self.const_seq(node('constant',name)),message,self.empty])
                b.write(self.state,lit(self.error_slot),record)
            return b.bind(op('fail',self.error_number(n.get('code'),n.get('uri',ERROR_URI))))
        if tag=='try_catch':return self.try_catch(n,env,b)
        if tag=='apply_templates':return self.apply(n,env,b)
        raise ValueError('no target rule for '+tag)

    def add_pair(self,b,pairs,key,v):
        # Compare as same-key across the supported atomic types.
        link=b.bind(field(pairs,1));loop=b.child(node('while',link))
        old=loop.bind(field(read(link),0))
        require(loop,op('not',call('sameMapKey',old,key,lit(0))),'XQDY0137')
        loop.set(link,data(link))
        push(b,pairs,b.record([key,v]))

    def lookup(self,b,p,it,keys,as_call=False):
        k,v=b.bind(read(it)),b.bind(data(it))
        require(b,either(eq(k,lit(ARRAY)),eq(k,lit(MAP))))
        if keys is None:
            each(b.branch(eq(k,lit(ARRAY))),v,lambda bb,s,i:append(bb,p,s))
            each(b.branch(eq(k,lit(MAP))),v,lambda bb,pair,i:append(bb,p,data(pair)))
            return
        if as_call:single(b,keys)
        def one(bb,key,i):
            append(bb,p,bb.bind(call('lookupOne',it,key,lit(1))))
        each(b,keys,one)

    def node_match(self,b,it,n,for_step=False):
        typ=n.get('type')
        need('schema' not in n.attrib,'schema declaration requires a schema-aware node boundary')
        from .jnodes import step_match,type_matches
        if typ.startswith('document-test-'):
            inner=self.unit.find(f"document-test[@id='{typ}']/element")
            from .node_functions import document_test
            return self.operation(b,('document-test',typ),[it],lambda block,item:document_test(self,block,item,inner))
        if typ=='jnode' or typ.startswith('jnode-test-'):return type_matches(self,b,it,n)
        if typ=='any' and not for_step:return generic_node(read(it))
        d=data(it)
        test=eq(read(it),lit(NODE))
        if typ not in ('any','node'):
            need(typ in KINDS,'node kind '+str(typ)+' is unavailable on this document boundary')
            test=both(test,eq(read(d),lit(KINDS[typ])))
        for fieldno,key in ((4,'name'),(5,'uri')):
            if key in n.attrib:test=both(test,call('string_eq',field(d,fieldno),self.string(n.get(key))))
        if 'annotationMask' in n.attrib:
            mask=int(n.get('annotationMask'))
            if typ=='attribute':return test if mask&4 else lit(0)
            need(typ=='element','type annotation requires an element or attribute test')
            if mask&3==3:return test
            if mask&3==0:return lit(0)
            annotation=field(d,self.annotation_slot)
            return both(test,annotation if mask&2 else op('not',annotation))
        if for_step and typ in ('any','element') and n.get('xnode')!='1':
            out=b.bind(test);jn=b.branch(eq(read(it),lit(JNODE)));jn.set(out,step_match(self,jn,it,n));return out
        return test

    def step(self,n,b,it):
        from .jnodes import register
        register(self)
        origin=b.bind(it);k=read(it)
        implicit=b.branch(either(eq(k,lit(ARRAY)),eq(k,lit(MAP))))
        implicit.set(origin,call('jRoot',implicit.vector([it])))
        it=origin;require(b,generic_node(read(it)))
        d=data(it);axis=n.get('axis');out=builder(b)
        if axis in ('parent','self'):
            cand=it if axis=='self' else field(d,2)
            yes=b.branch(nonzero(cand));push(yes.branch(self.node_match(yes,cand,n,True)),out,cand)
            return finish(b,out)
        jn=b.branch(eq(read(it),lit(JNODE)))
        if axis in ('attribute','namespace'):jn.bind(fail('XPTY0004'))
        else:jn.bind(call('jMaterialize',it))
        root=read(field(d,7))
        reverse=axis.startswith(('ancestor','preceding'))
        def one(bb,i):
            idx=op('sub',op('sub',read(root),lit(1)),i) if reverse else i
            cand=bb.bind(element(root,idx));c=bb.bind(data(cand))
            rank,origin=field(c,1),field(d,1)
            child=eq(field(c,2),it);attr=either(eq(read(c),lit(ATTR)),eq(read(c),lit(NAMESPACE)))
            if axis in ('attribute','namespace'):match=both(child,eq(read(c),lit(ATTR if axis=='attribute' else NAMESPACE)))
            elif axis=='child':match=both(child,op('not',attr))
            elif axis.startswith('descendant'):
                match=both(op('gt',rank,origin),both(op('lt',rank,field(d,3)),op('not',attr)))
            elif axis.startswith('ancestor'):
                match=both(op('lt',rank,origin),op('lt',origin,field(c,3)))
            elif axis.startswith(('following_sibling','preceding_sibling')):
                match=both(op('not',either(attr,either(eq(read(d),lit(ATTR)),eq(read(d),lit(NAMESPACE))))),
                           both(eq(field(c,2),field(d,2)),op('lt' if reverse else 'gt',rank,origin)))
            elif axis.startswith('following'):match=both(op('ge',rank,field(d,3)),op('not',attr))
            elif axis.startswith('preceding'):match=both(op('le',field(c,3),origin),op('not',attr))
            else:raise ValueError('unsupported axis '+axis)
            if axis.endswith('_or_self'):match=either(match,eq(cand,it))
            hit=bb.branch(both(match,self.node_match(bb,cand,n,True)));push(hit,out,cand)
        b.loop(read(root),one)
        return finish(b,out)

    def matches_type(self,b,it,n):
        typ=n.get('type')
        if typ=='item':return lit(1)
        if typ=='jnode' or typ.startswith('jnode-test-'):
            from .jnodes import type_matches
            return type_matches(self,b,it,n)
        from .calendar_values import TAGS as calendar_tags, calendar_kind, compatible as calendar_compatible
        from .durations import TAGS as duration_tags, duration_kind
        if typ in calendar_tags:return calendar_compatible(read(it),lit(calendar_tags[typ])) if typ=='dateTime' else eq(read(it),lit(calendar_tags[typ]))
        if typ in duration_tags:return duration_kind(read(it)) if typ=='duration' else eq(read(it),lit(duration_tags[typ]))
        if typ=='atomic':
            from .decimals import number_kind
            k=read(it);return either(either(either(calendar_kind(k),either(binary_kind(k),duration_kind(k))),number_kind(k)),either(string_kind(k),either(eq(k,lit(QNAME)),eq(k,lit(BOOL)))))
        if typ=='decimal':
            from .integers import numeric
            return either(numeric(read(it)),eq(read(it),lit(DEC)))
        if typ=='numeric':
            from .decimals import number_kind
            return number_kind(read(it))
        if typ in INTEGER_TYPES:
            from .integers import numeric
            lo,hi,_,_=INTEGER_TYPES[typ];annotation=field(it,2)
            return both(numeric(read(it)),both(op('ge',annotation,lit(lo)),op('le',annotation,lit(hi))))
        if typ=='integer':
            from .integers import numeric
            return numeric(read(it))
        if typ=='function':return either(eq(read(it),lit(ARRAY)),either(eq(read(it),lit(MAP)),eq(read(it),lit(CLOSURE))))
        if typ=='string':return xs_string(read(it))
        if typ in STRING_TYPES:
            lo,hi=STRING_TYPES[typ]
            return both(op('ge',read(it),lit(lo)),op('le',read(it),lit(hi)))
        if typ in TAGS:return eq(read(it),lit(TAGS[typ]))
        if typ.startswith('record-type-'):
            from .record_types import matches
            return self.operation(b,('record-match',typ),[it],lambda inner,item:matches(self,inner,item,typ))
        if typ.startswith(('member-type-','entry-type-')):
            array=typ.startswith('member-type-')
            schema=self.unit.find(f"*[@id='{typ}']")
            ok=b.bind(eq(read(it),lit(ARRAY if array else MAP)))
            matching=b.branch(ok)
            def entry(bb,member,i):
                if not array:
                    bb.set(ok,self.matches_type(bb,read(member),schema[0]))
                    bb.branch(op('not',ok)).body.append(node('break'))
                seq=member if array else data(member)
                test=self.type_test(node('instance_of',**schema[-1].attrib),bb,seq)
                bb.set(ok,data(element(test,lit(0))))
                bb.branch(op('not',ok)).body.append(node('break'))
            each(matching,data(it),entry)
            return ok
        if typ.startswith('signature-'):
            symbol='matchSignature'+typ.split('-')[1]
            if self.program.find(f"function[@name='{symbol}']") is None:
                fn=self.helper(symbol,['state','value']);item=reg('value');kind=read(item)
                signature=self.unit.find(f"signature[@id='{typ}']")
                closure=fn.branch(eq(kind,lit(CLOSURE)))
                annotation=closure.bind(call('closureSignature',data(item)))
                for t in self.unit.find(f"subtypes[@id='{typ}']").get('ids').split():
                    result(closure.branch(eq(annotation,lit(int(t)))),lit(1))
                for label,k in (('map',MAP),('array',ARRAY)):
                    if signature.get(label)!='yes':continue
                    collection=fn.branch(eq(kind,lit(k)))
                    wanted=signature.find('result')
                    if wanted.get('type')!='item' or wanted.get('occurrence')!='7':
                        def check(bb,entry,i):
                            v=data(entry) if k==MAP else entry
                            matches=self.type_test(node('instance_of',**wanted.attrib),bb,v)
                            result(bb.branch(op('not',data(element(matches,lit(0))))),lit(0))
                        each(collection,data(item),check)
                    result(collection,lit(1))
                result(fn,lit(0))
            return call(symbol,self.state,it)
        if typ.startswith('enum-'):
            test=b.bind(lit(0))
            string=b.branch(xs_string(read(it)))
            for member in self.unit.find(f"enum[@id='{typ}']"):
                string.branch(call('string_eq',data(it),self.string(member.get('text')))).set(test,lit(1))
            return test
        if typ.startswith('choice-'):
            test=lit(0)
            for choice in self.unit.find(f"choice[@id='{typ}']"):
                test=either(test,self.matches_type(b,it,choice))
            return test
        return self.node_match(b,it,n)

    def adapter(self, typ):
        if typ not in self.adapters:
            from .traversal import callback
            signature=self.unit.find(f"signature[@id='{typ}']")
            params=signature.findall('parameter')
            arity=len(params);target=0x80000000+len(self.adapters)
            self.adapters[typ]=(target,arity)
            names=['a'+str(i) for i in range(arity)]
            b=self.helper('adapt'+str(target),['state','active','original',*names])
            args=[self.type_test(node('coerce',**p.attrib),b,reg(a)) for p,a in zip(params,names)]
            actual=callback(self,b,reg('original'),args)
            result(b,self.type_test(node('coerce',**signature.find('result').attrib),b,actual))
        return self.adapters[typ]

    def type_test(self,n,b,s):
        typ=n.get('type');occ=int(n.get('occurrence'))
        need(occ in (1,2,3,6,7),'unknown occurrence')
        from .implicit import atomic, sequence as coerce_atomic
        if n.tag=='coerce':
            if atomic(self,typ):
                s=coerce_atomic(self,b,s,typ)
            elif typ.startswith('choice-'):
                from .choice_coercion import sequence as coerce_choice
                s=coerce_choice(self,b,s,typ)
            elif self.jnodes and typ not in ('item','any','jnode'):
                from .jnodes import unwrap
                s=unwrap(self,b,s,typ)
        test=b.bind(lit(1))
        if not occ&1:b.set(test,nonzero(read(s)))
        if not occ&2:b.set(test,op('not',read(s)))
        elif not occ&4:b.set(test,both(test,op('le',read(s),lit(1))))
        if typ.startswith('record-type-') and n.tag=='coerce':
            from .record_types import convert
            from .collection_coercion import convert_vector
            require(b,test)
            return convert_vector(b,s,lambda bb,it:self.operation(bb,('record-coerce',typ),[it],
                                  lambda inner,item:convert(self,inner,item,typ)))
        if typ.startswith(('entry-type-', 'member-type-')) and n.tag=='coerce':
            from .collection_coercion import sequence
            require(b,test)
            return sequence(self,b,s,typ)
        if typ.startswith('signature-') and n.tag=='coerce':
            require(b,test)
            target,arity=self.adapter(typ)
            converted=vector_space(b,read(s))
            def wrap(bb,it,i):
                require(bb,op('le',call('functionArity',it),lit(arity)))
                wrapped=bb.bind(it)
                needed=bb.branch(op('not',self.matches_type(bb,it,n)))
                needed.set(wrapped,box(needed,CLOSURE,needed.record([lit(target),it])))
                bb.write(converted,add1(i),wrapped)
            each(b,s,wrap)
            return converted
        if typ!='item':
            each(b,s,lambda bb,it,i:bb.set(test,both(test,self.matches_type(bb,it,n))))
        if n.tag=='instance_of':return value(b,BOOL,test)
        require(b,test,'XPDY0050' if n.tag=='treat' else 'XPTY0004');return s

    def cast(self,n,b,s):
        from .integers import numeric
        from .decimals import number_kind
        typ=n.get('type');subtype=typ if typ in INTEGER_TYPES else None
        if subtype:typ='integer'
        from .calendar_values import TAGS as calendar_tags, calendar_kind, compatible as calendar_compatible
        from .durations import TAGS as duration_tags, duration_kind
        need(typ in STRING_TYPES or typ in calendar_tags or typ in duration_tags or typ in ('hexBinary','base64Binary','boolean','string','integer','decimal','anyURI','untypedAtomic','float','double'),'cast to '+typ)
        test=n.tag=='castable';optional=n.get('optional')=='1';out=b.bind(self.empty)
        if test:
            out=b.bind(value(b,BOOL,lit(0)))
            atomized=b.bind(s);code=b.bind(lit(0))
            guard=b.child(node('protect',error=code.get('name')))
            guard.set(atomized,call('atomizeSeq',s))
            handler=guard.child(node('handler'))
            handler.branch(op('ne',code,lit(ERRORS['FOTY0013']))).bind(op('fail',code))
            # A sequence of length two is uncastable to every supported
            # singleton target. Its entries are never inspected.
            handler.set(atomized,self.constant_words([0,0]));s=atomized
        else:s=b.bind(call('atomizeSeq',s))
        empty=b.branch(op('not',read(s)))
        if test:empty.set(out,value(empty,BOOL,lit(int(optional))))
        elif not optional:empty.bind(fail('XPTY0004'))
        if not test:require(b,op('le',read(s),lit(1)))
        one=b.branch(eq(read(s),lit(1)));it=one.bind(element(s,lit(0)));k=one.bind(read(it));v=one.bind(data(it))
        converted=one.bind(lit(0))
        if typ in STRING_TYPES:
            from .string_types import convert
            one.set(converted,convert(one,typ,one.bind(call('itemText',it))))
            if not test:require(one,converted,'FORG0001')
        elif typ in calendar_tags:
            from .calendar_values import convert
            one.set(converted,self.operation(one,('cast-calendar',typ,test),[it],lambda bb,item:convert(self,bb,typ,item,test)))
        elif typ in duration_tags:
            from .durations import convert
            one.set(converted,convert(self,one,typ,it,test))
        elif typ in ('hexBinary','base64Binary'):
            binary=one.branch(binary_kind(k));binary.set(converted,box(binary,TAGS[typ],v))
            text=one.branch(either(xs_string(k),eq(k,lit(UNTYPED))))
            text.set(converted,call('parseHex' if typ=='hexBinary' else 'parseBase64',v))
        elif typ in ('float','double'):
            one.set(converted,call('toFloating',lit(TAGS[typ]),it))
        elif typ=='decimal':
            one.branch(eq(k,lit(DEC))).set(converted,it)
            integer=one.branch(numeric(k));integer.set(converted,call('makeDecimal',it,lit(0)))
            boolean=one.branch(eq(k,lit(BOOL)));boolean.set(converted,call('makeDecimal',box(boolean,INT,v),lit(0)))
            one.branch(either(xs_string(k),eq(k,lit(UNTYPED)))).set(converted,call('parseDecimal',v))
        elif typ=='integer':
            dec=one.branch(eq(k,lit(DEC)));dec.set(converted,call('numberOp',lit(3),it,box(dec,INT,lit(1))))
            one.branch(numeric(k)).set(converted,it)
            boolean=one.branch(eq(k,lit(BOOL)));boolean.set(converted,box(boolean,INT,v))
            text=one.branch(either(xs_string(k),eq(k,lit(UNTYPED))));text.set(converted,call('parseInteger',v))
        elif typ=='boolean':
            dec=one.branch(eq(k,lit(DEC)));coeff=dec.bind(read(v))
            dec.set(converted,box(dec,BOOL,either(op('ne',read(coeff),lit(INT)),nonzero(data(coeff)))))
            num=one.branch(numeric(k));num.set(converted,box(num,BOOL,either(op('ne',k,lit(INT)),nonzero(v))))
            one.branch(eq(k,lit(BOOL))).set(converted,it)
            text=one.branch(either(xs_string(k),eq(k,lit(UNTYPED))));lex=text.bind(call('normalize',v))
            for word,bit in [('1',1),('true',1),('0',0),('false',0)]:
                hit=text.branch(call('string_eq',lex,self.string(word)));hit.set(converted,box(hit,BOOL,lit(bit)))
        elif typ=='anyURI':
            text=one.branch(string_kind(k));text.set(converted,box(text,URI,call('normalize',v)))
        else:
            atom=one.branch(either(either(either(calendar_kind(k),either(binary_kind(k),duration_kind(k))),number_kind(k)),either(string_kind(k),either(eq(k,lit(BOOL)),eq(k,lit(QNAME))))))
            atom.set(converted,box(atom,STR if typ=='string' else UNTYPED,atom.bind(call('itemText',it))))
        if self.floats and typ in ('integer','decimal','boolean'):
            fp=one.branch(floating(k));cl=fp.bind(op('fp-calc',lit(0),lit(9),v,lit(0)))
            if typ=='boolean':
                fp.set(converted,box(fp,BOOL,op('not',op('mod',cl,lit(2)))))
            else:
                if not test:require(fp,op('lt',cl,lit(2)),'FOCA0002')
                finite=fp.branch(op('lt',cl,lit(2)))
                dec=finite.bind(call('floatDecimal',it,lit(1 if typ=='decimal' else 2)))
                if typ=='integer':dec=finite.bind(call('numberOp',lit(3),dec,self.atomic_constant(INT,1)))
                finite.set(converted,dec)
        if typ=='integer' and self.integer_annotations:
            valid=one.branch(converted)
            if subtype:
                tag,_,low,high=INTEGER_TYPES[subtype];fits=lit(1)
                if low is not None:fits=op('ge',call('integerOrder',converted,self.integer_literal(low)),lit(1))
                if high is not None:fits=both(fits,op('le',call('integerOrder',converted,self.integer_literal(high)),lit(1)))
                ok=valid.branch(fits);ok.set(converted,ok.record([read(converted),data(converted),lit(tag)]))
                invalid=ok.child(node('else'));invalid.set(converted,lit(0))
                if not test:invalid.bind(fail('FORG0001'))
            else:valid.set(converted,self.base_integer(valid,converted))
        if test:one.set(out,value(one,BOOL,nonzero(converted)))
        else:
            invalid=one.branch(op('not',converted))
            invalid.branch(either(xs_string(k),eq(k,lit(UNTYPED)))).bind(fail('FORG0001'))
            invalid.bind(fail('XPTY0004'))
            one.set(out,one.vector([converted]))
        return out

    def ordered(self,b,s):
        result(b.branch(op('le',read(s),lit(1))),s)
        first=b.bind(generic_node(read(element(s,lit(0)))))
        each(b,s,lambda bb,it,i:require(bb,eq(generic_node(read(it)),first),'XPTY0018'))
        result(b.branch(op('not',first)),s)
        # Insertion into an already ordered path is constant-time per node.
        # Distinct trees have a stable implementation-defined order per run.
        out=vector_space(b,read(s))
        def place(bb,it,i):
            j=bb.bind(i);d=bb.bind(data(it));loop=bb.child(node('while',j))
            prev=loop.bind(read(out,j));pd=loop.bind(data(prev))
            smaller=either(op('lt',field(d,7),field(pd,7)),
                           both(eq(field(d,7),field(pd,7)),op('lt',field(d,1),field(pd,1))))
            loop.branch(op('not',smaller)).body.append(node('break'))
            loop.write(out,add1(j),prev);loop.set(j,op('sub',j,lit(1)))
            bb.write(out,add1(j),it)
        each(b,s,place)
        length=b.bind(lit(0));prev=b.bind(lit(0))
        def unique(bb,it,i):
            yes=bb.branch(op('ne',prev,it));yes.set(length,add1(length));yes.write(out,length,it);yes.set(prev,it)
        each(b,out,unique);b.write(out,lit(0),length);return out

    def promote_untyped(self,b,it):
        raw=b.branch(eq(read(it),lit(UNTYPED)));raw.set(it,call('toFloating',lit(DOUBLE),it))
        require(raw,it,'FORG0001');return it

    def binary(self,name,b,s,t,default=CODEPOINT):
        boolean=lambda x:value(b,BOOL,x)
        if name.startswith(('general_','value_')):
            s=b.bind(call('atomizeSeq',s));t=b.bind(call('atomizeSeq',t))
            general=name.startswith('general')
            relation=name.split('_',1)[1]
            tests={'equal':('eq',1),'not_equal':('ne',1),'less':('eq',0),'less_or_equal':('le',1),
                   'greater':('eq',2),'greater_or_equal':('ge',1)}
            op_name,want=tests[relation];found=b.bind(lit(0))
            if not general:
                require(b,both(op('le',read(s),lit(1)),op('le',read(t),lit(1))))
            def left(bb,a,i):
                def right(cc,c,j,a=a):
                    if general and self.untyped:
                        a1=cc.bind(call('generalOperand',self.state,a,c));c=cc.bind(call('generalOperand',self.state,c,a));a=a1
                    cmp=call('collatedCmp',a,c,lit(COLLATIONS.index(default))) if default!=CODEPOINT else call('atomicCmp',a,c)
                    if relation in ('equal','not_equal'):
                        special=both(eq(read(a),lit(QNAME)),eq(read(c),lit(QNAME)))
                        if self.durations:
                            from .durations import duration_kind
                            special=either(special,both(duration_kind(read(a)),duration_kind(read(c))))
                        names=cc.branch(special)
                        equal=call('sameAtomic',a,c,lit(0))
                        named_hit=names.branch(equal if relation=='equal' else op('not',equal))
                        named_hit.set(found,lit(1));named_hit.body.append(node('break'))
                        cc=names.child(node('else'))
                    order=cc.bind(cmp);match=op(op_name,order,lit(want))
                    if relation=='greater_or_equal':match=both(op('lt',order,lit(3)),match)
                    hit=cc.branch(match)
                    hit.set(found,lit(1));hit.body.append(node('break'))
                each(bb,t,right);bb.branch(found).body.append(node('break'))
            each(b,s,left)
            if general:return boolean(found)
            out=b.bind(self.empty);yes=b.branch(both(read(s),read(t)));yes.set(out,value(yes,BOOL,found));return out
        if name in ('union','intersect','except'):
            p=builder(b)
            for seq in (s,t):each(b,seq,lambda bb,it,i:require(bb,generic_node(read(it))))
            if name=='union':append(b,p,s);append(b,p,t)
            else:
                def probe(bb,it,i):
                    found=bb.bind(lit(0))
                    def hit(cc,other,j):
                        yes=cc.branch(eq(it,other));yes.set(found,lit(1));yes.body.append(node('break'))
                    each(bb,t,hit);push(bb.branch(found if name=='intersect' else op('not',found)),p,it)
                each(b,s,probe)
            return self.operation(b,('document_order',),[finish(b,p)],self.ordered)
        if name in ('is','is_not','precedes','follows','precedes_or_is','follows_or_is'):
            out=b.bind(self.empty);require(b,both(op('le',read(s),lit(1)),op('le',read(t),lit(1))))
            yes=b.branch(both(read(s),read(t)))
            left=element(s,lit(0));right=element(t,lit(0))
            require(yes,both(generic_node(read(left)),generic_node(read(right))))
            x=data(left);y=data(right)
            if name in ('is','is_not'):test=op('eq' if name=='is' else 'ne',x,y)
            else:
                k={'precedes':'lt','follows':'gt','precedes_or_is':'le','follows_or_is':'ge'}[name]
                a,c=field(x,7),field(y,7)
                test=either(op('lt' if k in ('lt','le') else 'gt',a,c),both(eq(a,c),op(k,field(x,1),field(y,1))))
            yes.set(out,value(yes,BOOL,test));return out
        if name=='concatenate':
            p=builder(b)
            for seq in (s,t):
                atoms=b.bind(call('atomizeSeq',seq))
                each(b,atoms,lambda bb,it,i:append(bb,p,bb.bind(call('itemText',it))))
            return value(b,STR,finish(b,p))
        ops={'add':'add','subtract':'sub','multiply':'mul','integer_divide':'div','modulo':'mod','divide':'divide'}
        need(name in ops or name=='range','unsupported binary operator '+name)
        s=b.bind(call('atomizeSeq',s));t=b.bind(call('atomizeSeq',t))
        out=b.bind(self.empty);bb=b.branch(both(read(s),read(t)))
        x=single(bb,s);y=single(bb,t)
        if self.untyped and name!='range':
            self.promote_untyped(bb,x);self.promote_untyped(bb,y)
        if name=='range':
            from .integers import numeric
            require(bb,both(numeric(read(x)),numeric(read(y))))
            p=builder(bb);current=bb.bind(x)
            loop=bb.child(node('while',op('le',call('integerOrder',current,y),lit(1))))
            push(loop,p,current);loop.set(current,call('integerOp',lit(0),current,box(loop,INT,lit(1))))
            bb.set(out,finish(bb,p))
        else:
            code={'add':0,'subtract':1,'multiply':2,'integer_divide':3,'modulo':4,'divide':5}[name]
            if self.calendars and self.durations and name in ('add','subtract'):
                from .calendar_values import arithmetic, calendar_kind
                dates=bb.branch(either(calendar_kind(read(x)),calendar_kind(read(y))))
                atom=self.operation(dates,('calendar-arithmetic',name),[x,y],lambda cb,left,right:arithmetic(self,cb,name,left,right))
                dates.set(out,dates.vector([atom]))
                bb=dates.child(node('else'))
            if self.durations:
                from .durations import arithmetic_operation, duration_kind
                temporal=bb.branch(either(duration_kind(read(x)),duration_kind(read(y))))
                atom=arithmetic_operation(self,temporal,name,x,y)
                temporal.set(out,temporal.vector([atom]))
                bb=temporal.child(node('else'))
            bb.set(out,bb.vector([bb.bind(call('numberOp',lit(code),x,y))]))
        return out

    def string_of(self,b,s):
        require(b,op('le',read(s),lit(1)))
        text=b.bind(self.empty_string);yes=b.branch(read(s));yes.set(text,call('itemText',element(s,lit(0))));return text

    def reference_key(self,ns,name,arity,n=None):
        from .lexical_qnames import SENSITIVE,scope
        context=scope(self,n) if (ns,name) in SENSITIVE else self.default_collation(n)
        from .resources import TEXT_READS
        if ns=='fn' and name in ('static-base-uri','resolve-uri','doc','doc-available',*DOCUMENT_FUNCTIONS,*TEXT_READS):context=self.static_base(n)
        if ns=='fn' and name=='system-property':context=scope(self,n,stylesheet=True)
        if ns=='fn' and name=='system-properties':
            module=(int(n.get('module',0)) if n is not None else 0) or self.module
            context=self.modules[module].get('stylesheet')=='1'
        return (ns,name,arity,context)

    def static_base(self,n=None):
        module=int(n.get('module','0')) if n is not None else 0
        return self.modules[module or self.module].get('base','')

    def static_base_value(self,b,base):
        return value(b,URI,self.string(base)) if base else self.empty

    def default_collation(self,n=None):
        module=int(n.get('module','0')) if n is not None else 0
        return self.modules[module or self.module].get('collation') or CODEPOINT

    def collation(self,b,seq,default):
        mode=b.bind(lit(COLLATIONS.index(default)))
        if seq is not None:
            present=b.branch(read(seq));uri=typed(present,single(present,seq),STR)
            self.unicode_collation=True
            present.set(mode,call('string_eq',uri,self.string(ASCII_CASE)))
            present.branch(call('string_eq',uri,self.string(UNICODE_CASE))).set(mode,lit(2))
            require(present,either(mode,call('string_eq',uri,self.string(CODEPOINT))),'FOCH0002')
        return mode

    def builtin(self,ns,name,args,b,default=CODEPOINT):
        arity=len(args);s=args[0] if arity else None
        if ns=='regex-method':
            from .regex_records import method
            return method(self,b,name,args,default)
        if ns=='fn' and name in ('doc','doc-available'):
            from .document_reads import lower as document_read
            return document_read(self,b,name,args,default)
        from .resources import TEXT_READS,packaged_text
        if ns=='fn' and name in TEXT_READS and (arity==1 or name=='csv-doc' and arity==2):
            return packaged_text(self,b,name,args,default)
        if (ns,name)==('fn','resolve-uri') and arity in (1,2):
            base=value(b,STR,self.string(default)) if default else self.empty
            text=self.invoke(b,self.standard['uri-internal','resolve-reference',3],
                             [s,args[1] if arity==2 else self.empty,base])
            out=b.bind(self.empty);present=b.branch(read(text))
            present.set(out,value(present,URI,data(element(text,lit(0)))))
            return out
        if (ns,name,arity)==('fn','base-uri',1):
            out=b.bind(self.empty)
            present=b.branch(read(s))
            desc=typed(present,single(present,s),NODE)
            origin=field(field(desc,7),2)
            found=self.invoke(present,self.standard['uri-internal','node-base',2],
                              [s,value(present,STR,origin)],active=lit(0))
            present.set(out,found)
            return out
        from .identifiers import NAMES as identifying
        if ns=='fn' and name in identifying and arity==2:
            from .identifiers import selection
            return selection(self,b,name,args)
        if ns=='fn' and name in ('trace','message') and arity in (1,2):
            # No diagnostic sink is installed in the freestanding interface.
            if arity==2:self.type_test(node('coerce',type='string',occurrence='3'),b,args[1])
            return s if name=='trace' else self.empty
        if (ns,name,arity)==('xslt-private','xslt-message',3):return self.empty
        if (ns,name,arity)==('xslt-private','xslt-assertions-enabled',0):return value(b,BOOL,lit(1))
        if ns=='fn' and name in ('system-property','system-properties','available-system-properties'):
            from .system_properties import lower
            return lower(self,b,name,args,default)
        if (ns,name,arity)==('fn','static-base-uri',0):return self.static_base_value(b,default)
        if (ns,name) in (('xslt-private','for-each-group'),('xquery-private','group-by')):
            # A grouping specification uses an empty URI for its lexical default.
            uris=builder(b)
            def resolve(bb,it,_):
                uri=bb.bind(it);implicit=bb.branch(op('not',read(typed(bb,it,STR))))
                implicit.set(uri,box(implicit,STR,self.string(default)))
                push(bb,uris,uri)
            each(b,args[2],resolve)
            args=[*args[:2],finish(b,uris)]
        if (ns,name,arity) in self.standard:
            answer=self.invoke(b,self.standard[ns,name,arity],args)
            if name=='csv-to-xml' and self.observes_base:
                present=b.branch(read(answer))
                present.write(field(data(element(answer,lit(0))),7),lit(2),self.string(default))
            return answer
        if self.calendars and ns=='fn':
            from .calendar_values import ADJUST, COMPONENTS, adjust, combine, component, library, month_length, pack
            from .evaluation_clock import CURRENT, current
            if name in CURRENT and arity==0:
                return self.operation(b,('evaluation-clock',name),[],lambda block: current(self,block,CURRENT[name]))
            if name in ADJUST and arity in (1,2):return adjust(self,b,ADJUST[name],args)
            if name=='unix-dateTime' and arity in (0,1):return b.vector([pack(self,b,'dateTimeStamp',library(self,b,'unix-time',[s if arity else self.empty]))])
            if name in COMPONENTS and arity==1:return component(self,b,name,s)
            if name=='days-in-month' and arity==1:return month_length(self,b,s)
            if name=='dateTime' and arity==2:return combine(self,b,*args)
        if ns=='fn' and (name=='implicit-timezone' and arity==0 or name in ('seconds','duration-to-seconds') and arity==1):
            from .durations import seconds
            return seconds(self,b,name,s)
        if ns=='fn' and name.endswith('-from-duration') and arity==1:
            from .durations import PARTS, component
            part=name.removesuffix('-from-duration')
            if part in PARTS:return component(self,b,part,s)
        if ns=='fn' and name=='current' and arity in (0,1):
            # The XSLT frontend passes the item from the outermost expression.
            # A dynamically invoked current#0 has no such item.
            return s if arity else b.bind(op('fail',self.error_number('XTDE1360')))
        if arity==1 and ((ns=='fn' and name in ('jtree','jkey','jvalue')) or (ns=='array' and name in ('members','of-members'))):
            from .jnodes import builtin
            return builtin(self,b,ns,name,args)
        if ns=='fn' and name=='document-uri' and arity==1:
            from .resources import document_uri
            return document_uri(self,b,s)
        if ns=='fn' and name=='type-of' and arity==1:
            from .type_information import sequence_type
            return sequence_type(self,b,s)
        if ns=='fn' and name=='apply' and arity==2:
            self.uses_apply=True
            return b.bind(call('applyArguments',self.state,reg('active'),single(b,s),typed(b,single(b,args[1]),ARRAY)))
        if ns=='fn' and name in ('parse-json','json-to-xml') and arity in (1,2):
            from .json_values import options, register
            xml=name=='json-to-xml'
            reader=register(self,arity==2,xml);out=b.bind(self.empty);given=b.branch(read(s))
            text=typed(given,single(given,s),STR)
            params=[options(self,given,args[1],xml),self.state,reg('active')] if arity==2 else []
            parsed=given.bind(call(reader,text,*params))
            if xml:
                from .json_values import ESCAPE
                escaped=value(given,BOOL,field(params[0],ESCAPE) if params else lit(0))
                parsed=self.invoke(given,self.standard['json-internal','json-document',2],[parsed,escaped])
                if self.observes_base:
                    given.write(field(data(element(parsed,lit(0))),7),lit(2),self.string(default))
            given.set(out,parsed);return out
        if (ns,name) in (('xs','QName'),('fn','parse-QName')) and arity==1:
            from .lexical_qnames import lower
            return lower(self,b,s,default,parse=ns=='fn')
        if ns=='xs' and arity==1:
            if name=='numeric':
                from .composite_cast import lower
                return lower(self,b,s,node('cast',type=name,optional='1'),())
            return self.cast(node('cast',type=name,optional='1'),b,s)
        if ns=='fn' and name=='function-name' and arity==1:
            self.uses_function_name=True
            return b.bind(call('functionName',single(b,s)))
        if ns=='fn' and name in ('local-name-from-QName','prefix-from-QName','namespace-uri-from-QName') and arity==1:
            out=b.bind(self.empty);yes=b.branch(read(s));q=typed(yes,single(yes,s),QNAME)
            if name=='namespace-uri-from-QName':yes.set(out,value(yes,URI,data(q)))
            else:
                part=read(q) if name=='local-name-from-QName' else field(q,2)
                found=yes.branch(read(part));found.set(out,value(found,STRING_TYPES['NCName'][0],part))
            return out
        if ns=='operator':
            from .operators import invoke
            return invoke(self,b,name,args,default)
        if ns=='fn' and name in ('highest','lowest'):
            from .sorting import extreme
            return extreme(self,b,name,args,default)
        if ns in ('array','fn') and name in ('sort','sort-with','sort-by'):
            from .sorting import sort
            return sort(self,b,ns=='array',name,args,default)
        if ns=='map' and name in ('build','merge'):
            from .map_assembly import assemble
            return assemble(self,name,args,b)
        from .subsequence_search import NAMES as subsequences,search
        if ns=='fn' and name in subsequences:return search(self,b,name,args,default)
        from .traversal import NAMES,traverse
        if name in NAMES.get(ns,()):return traverse(self,ns,name,args,b)
        from .library import builtin
        lowered=builtin(self,ns,name,args,b,default)
        if lowered is not None:return lowered
        if ns=='array' and name in ('put','subarray') and arity in (2,3):
            from .collection_ops import index_word
            arr=typed(b,single(b,s),ARRAY);index=index_word(b,single(b,args[1]))
            if name=='put':
                need(arity==3,'array:put arity')
                require(b,both(nonzero(index),op('le',index,read(arr))),'FOAY0001')
                copied=b.bind(call('slice',arr,lit(0),read(arr)));b.write(copied,index,args[2])
            else:
                require(b,both(nonzero(index),op('le',index,add1(read(arr)))),'FOAY0001')
                offset=b.bind(op('sub',index,lit(1)));available=b.bind(op('sub',read(arr),offset))
                length=b.bind(available)
                if arity==3:
                    supplied=b.branch(read(args[2]));supplied.set(length,index_word(supplied,single(supplied,args[2]),'FOAY0002'))
                require(b,op('le',length,available),'FOAY0001')
                copied=b.bind(call('slice',arr,offset,length))
            return value(b,ARRAY,copied)
        if ns=='array' and name=='append' and arity==2:
            arr=typed(b,single(b,s),ARRAY);p=builder(b);append(b,p,arr);push(b,p,args[1])
            return value(b,ARRAY,finish(b,p))
        if ns=='map' and name=='put' and arity==3:
            pairs=typed(b,single(b,s),MAP);key=single(b,args[1])
            slot=b.bind(call('mapSlot',pairs,key));new_size=b.bind(op('add',read(pairs),op('not',slot)))
            copied=vector_space(b,new_size);each(b,pairs,lambda bb,entry,i:bb.write(copied,add1(i),entry))
            b.branch(op('not',slot)).set(slot,new_size)
            b.write(copied,slot,b.record([key,args[2]]))
            return value(b,MAP,copied)
        if ns=='array' and name=='size' and arity==1:return value(b,INT,read(typed(b,single(b,s),ARRAY)))
        if ns=='map' and name=='size' and arity==1:return value(b,INT,read(typed(b,single(b,s),MAP)))
        need(ns=='fn','unsupported function '+str(ns)+':'+str(name))
        if name=='tokenize' and arity==1:
            from .regex_ops import whitespace_tokens
            return whitespace_tokens(self,b,s)
        if name=='load-xquery-module':raise ValueError('dynamic evaluation is unsupported for compiled applications')
        if arity==0 and name in ('true','false'):return value(b,BOOL,lit(int(name=='true')))
        if name in ('concat','string-join'):
            p=builder(b)
            if name=='concat':
                for arg in args:
                    each(b,arg,lambda bb,it,i:append(bb,p,bb.bind(call('itemText',it))))
            else:
                need(arity in (1,2),'unsupported arity')
                sep=self.string_of(b,args[1]) if arity==2 else self.empty_string
                def part(bb,it,i):
                    append(bb.branch(i),p,sep);append(bb,p,bb.bind(call('itemText',it)))
                each(b,s,part)
            return value(b,STR,finish(b,p))
        if name=='default-collation' and arity==0:return value(b,STR,self.string(default))
        if name=='is-NaN' and arity==1:
            from .floats import nan
            yes=b.bind(lit(0))
            present=b.branch(read(s));it=single(present,s)
            if self.floats:present.set(yes,nan(it))
            return value(b,BOOL,yes)
        if name in ('duplicate-values','distinct-values') and arity in (1,2):
            mode=self.collation(b,args[1] if arity==2 else None,default)
            duplicates=name=='duplicate-values'
            seen=builder(b);out=builder(b) if duplicates else seen
            def unique(bb,it,i):
                link=bb.bind(data(seen))
                scan=bb.child(node('while',link))
                stored=scan.bind(read(link))
                representative=read(stored) if duplicates else stored
                scan.branch(call('sameAtomic',representative,it,mode)).body.append(node('break'))
                scan.set(link,data(link))
                fresh=bb.branch(op('not',link))
                push(fresh,seen,fresh.record([it,lit(0)]) if duplicates else it)
                if duplicates:
                    repeated=fresh.child(node('else'));entry=repeated.bind(read(link))
                    second=repeated.branch(op('not',data(entry)))
                    push(second,out,it);second.write(entry,lit(1),lit(1))
            each(b,s,unique);return finish(b,out)
        if name in ('compare','codepoint-equal','contains','starts-with','ends-with','substring-before','substring-after','substring-before-last','substring-after-last') and arity in (2,3):
            mode=self.collation(b,args[2] if arity==3 else None,default)
            if name in ('compare','codepoint-equal'):
                out=b.bind(self.empty);present=b.branch(both(read(s),read(args[1])))
                left=single(present,s);right=single(present,args[1])
                if name=='codepoint-equal':
                    present.set(out,value(present,BOOL,call('string_eq',typed(present,left,STR),typed(present,right,STR))))
                else:
                    order=present.bind(call('compareAtomic',left,right,mode))
                    less=present.branch(eq(order,lit(0)));less.set(out,value(less,NEG,self.string('1')))
                    other=less.child(node('else'));other.set(out,value(other,INT,eq(order,lit(2))))
                return out
            original=self.string_of(b,s);text=b.bind(original);part=b.bind(self.string_of(b,args[1]))
            if arity==3 or default==UNICODE_CASE:
                from .library import unicode_search
                full=b.branch(eq(mode,lit(2)));result(full,unicode_search(self,full,name,original,part))
            fold=b.branch(mode);fold.set(text,call('asciiFold',text));fold.set(part,call('asciiFold',part))
            if name=='starts-with':return value(b,BOOL,call('slice_eq',text,lit(0),part))
            if name=='ends-with':
                ok=b.bind(lit(0));fits=b.branch(op('le',read(part),read(text)))
                fits.set(ok,call('slice_eq',text,op('sub',read(text),read(part)),part))
                return value(b,BOOL,ok)
            out=b.bind(lit(0) if name=='contains' else self.empty_string)
            def probe(bb,index):
                i=bb.bind(op('sub',read(text),index)) if name.endswith('-last') else index
                found=bb.branch(call('slice_eq',text,i,part))
                if name=='contains':found.set(out,lit(1))
                elif name.startswith('substring-before'):found.set(out,call('slice',original,lit(0),i))
                else:
                    start=found.bind(op('add',i,read(part)))
                    found.set(out,call('slice',original,start,op('sub',read(text),start)))
                found.body.append(node('break'))
            b.loop(add1(read(text)),probe);return value(b,BOOL if name=='contains' else STR,out)
        if name=='string-to-codepoints' and arity==1:
            raw=self.string_of(b,s);p=builder(b)
            each(b,raw,lambda bb,ch,i:push(bb,p,box(bb,INT,ch)));return finish(b,p)
        need(arity==1,'unsupported function '+str(name)+'#'+str(arity))
        if name=='count':return value(b,INT,read(s))
        if name in ('empty','exists'):return value(b,BOOL,op('not',read(s)) if name=='empty' else nonzero(read(s)))
        if name in ('boolean','not'):
            x=self.truth(b,s);return value(b,BOOL,op('not',x) if name=='not' else x)
        if name in ('string','normalize-space','string-length'):
            text=self.string_of(b,s)
            if name=='string-length':return value(b,INT,read(text))
            return value(b,STR,text if name=='string' else b.bind(call('normalize',text)))
        if name in ('name','node-name'):
            out=b.bind(self.empty if name=='node-name' else value(b,STR,self.empty_string))
            yes=b.branch(read(s));d=typed(yes,single(yes,s),NODE)
            named=yes.branch(read(field(d,4)))
            q=box(named,QNAME,named.record([field(d,4),field(d,5),field(d,8)]))
            named.set(out,named.vector([q]) if name=='node-name' else value(named,STR,call('itemText',q)))
            return out
        if name in ('root','local-name','namespace-uri'):
            if name=='root':
                ifempty=b.bind(self.empty);yes=b.branch(read(s));it=single(yes,s);require(yes,generic_node(read(it)))
                tree=field(data(it),7);jn=yes.branch(eq(read(it),lit(JNODE)))
                jn.set(ifempty,jn.vector([data(tree)]));xml=jn.child(node('else'))
                xml.set(ifempty,xml.vector([element(read(tree),lit(0))]));return ifempty
            out=b.bind(self.empty_string);yes=b.branch(read(s))
            yes.set(out,field(typed(yes,single(yes,s),NODE),4 if name=='local-name' else 5))
            return value(b,URI if name=='namespace-uri' else STR,out)
        if name in ('head','tail','reverse'):
            p=builder(b)
            if name=='head':push(b.branch(read(s)),p,element(s,lit(0)))
            if name=='tail':each(b,s,lambda bb,it,i:push(bb.branch(i),p,it))
            if name=='reverse':b.loop(read(s),lambda bb,i:push(bb,p,read(s,op('sub',read(s),i))))
            return finish(b,p)
        raise ValueError('unsupported function fn:'+str(name)+'#'+str(arity))

    def sort(self,n,env,b,s):
        # Decorate once, bottom-up stable merge sort, then project the items.
        keys=n[1:];rows=vector_space(b,read(s));scratch=vector_space(b,read(s))
        modes=[];directions=[]
        for k in keys:
            mode=b.bind(lit(COLLATIONS.index(self.default_collation())))
            if k[0].tag!='absent':
                uri=self.string_of(b,self.atom(k[0],env,b));specified=b.branch(read(uri))
                self.unicode_collation=True
                specified.set(mode,call('string_eq',uri,self.string(ASCII_CASE)))
                specified.branch(call('string_eq',uri,self.string(UNICODE_CASE))).set(mode,lit(2))
                require(specified,either(mode,call('string_eq',uri,self.string(CODEPOINT))),'FOCH0002')
            modes.append(mode)
            desc=lit(int(k.get('descending')=='1'))
            if k[1].tag!='absent':
                order=self.string_of(b,self.atom(k[1],env,b))
                desc=b.bind(call('string_eq',order,self.string('descending')))
                require(b,either(desc,call('string_eq',order,self.string('ascending'))),'XTDE0030')
            directions.append(desc)
        def decorate(bb,it,i):
            local=self.focus(n,env,bb,it,i,read(s));fields=[it]
            for k in keys:
                v=self.expr(k[2],local,bb)
                if k.get('composite')=='0':require(bb,op('le',read(v),lit(1)))
                fields.append(v)
            bb.write(rows,add1(i),bb.record(fields))
        each(b,s,decorate)
        def before(bb,a,c):
            cmp=bb.bind(lit(1))
            for j,k in enumerate(keys,1):
                cc=bb.branch(eq(cmp,lit(1)));x,y=field(a,j),field(c,j)
                def compare_item(child,i):
                    child.branch(op('ge',i,read(y))).body.append(node('break'))
                    child.set(cmp,call('compareAtomic',element(x,i),element(y,i),modes[j-1]))
                    child.branch(op('ne',cmp,lit(1))).body.append(node('break'))
                cc.loop(read(x),compare_item)
                prefix=cc.branch(eq(cmp,lit(1)))
                less=op('lt',read(x),read(y))
                if k.get('greatest')=='1':
                    less=either(both(both(read(x),read(y)),less),both(read(x),op('not',read(y))))
                prefix.set(cmp,op('add',op('not',less),both(op('ne',read(x),read(y)),op('not',less))))
                cc.branch(directions[j-1]).set(cmp,op('sub',lit(2),cmp))
            return op('le',cmp,lit(1))
        from .sorting import merge_rows
        merge_rows(b,rows,scratch,read(s),before)
        each(b,rows,lambda bb,row,i:bb.write(rows,add1(i),read(row)))
        return rows

    def try_catch(self,n,env,b):
        final=n.find('finally')
        outer=b
        out=b.bind(self.empty);pending=b.bind(lit(0))
        if final is not None:b=outer.child(node('protect',error=pending.get('name')))
        code=b.bind(lit(0))
        guard=node('protect',error=code.get('name'));body=b.child(guard)
        body.set(out,self.expr(n[0],env,body))
        handler=body.child(node('handler'));handled=handler.bind(lit(0))
        from .error_details import catch_body,observed
        if self.error_slot:
            payload=handler.bind(field(self.state,self.error_slot))
            handler.write(self.state,lit(self.error_slot),lit(0))
            q=handler.bind(call('caughtQName',code,payload))
            location=handler.bind(field(self.state,self.location_slot)) if self.location_slot else lit(0)
        for c in n.findall('catch'):
            cond=lit(0)
            for test in c[:-1]:
                need(test.tag=='test' and 'unavailable' not in test.attrib,'unsupported error name test')
                if not test.attrib:cond=lit(1);break
                if len(test.attrib)==2:
                    matched=eq(code,self.error_number(test.get('name'),test.get('uri')))
                elif 'uri' in test.attrib:matched=call('string_eq',data(data(q)),self.string(test.get('uri')))
                else:matched=call('string_eq',read(data(q)),self.string(test.get('name')))
                cond=either(cond,matched)
            hit=handler.branch(both(op('not',handled),cond))
            local=env
            if observed(self,c):
                local=dict(env)
                local[c.get('slot')]=hit.bind(call('caughtDetails',q,payload,location))
            hit.set(handled,lit(1));hit.set(out,self.expr(catch_body(self,c),local,hit))
        missed=handler.branch(op('not',handled))
        if self.error_slot:missed.write(self.state,lit(self.error_slot),payload)
        missed.bind(op('fail',code))
        if final is not None:
            b.child(node('handler'))
            if self.error_slot:
                saved_payload=outer.bind(field(self.state,self.error_slot))
                outer.write(self.state,lit(self.error_slot),lit(0))
            if self.location_slot:saved_location=outer.bind(field(self.state,self.location_slot))
            last=self.expr(final[0],env,outer)
            outer.branch(nonzero(read(last))).bind(op('fail',self.error_number('XQTY0153')))
            rethrow=outer.branch(pending)
            if self.error_slot:rethrow.write(self.state,lit(self.error_slot),saved_payload)
            if self.location_slot:rethrow.write(self.state,lit(self.location_slot),saved_location)
            rethrow.bind(op('fail',pending))
        return out

    def apply(self,n,env,b):
        search=n.get('search')
        mode=n.get('mode')
        active=reg('active')
        f=self.current_function
        def slot(key):
            i=n.get(key) if n.get(key)!='0' else f.get(key)
            return env[i] if i in env else self.empty
        explicit=n[0].tag!='absent'
        s=self.atom(n[0],env,b) if explicit else slot('item')
        empty_map=value(b,MAP,self.empty)
        params=[self.atom(x,env,b) if x.tag!='absent' else empty_map for x in n[1:3]]
        separator=self.atom(n[3],env,b) if n[3].tag!='absent' else None
        p=builder(b)
        if mode=='0':
            targets=[m.get('id') for m in self.unit.findall('mode')]
        else:targets=[mode]
        self.modes.update(targets)
        def one(bb,it,i):
            if separator is not None:append(bb.branch(i),p,separator)
            pos=value(bb,INT,add1(i)) if explicit else slot('position')
            size=value(bb,INT,read(s)) if explicit else slot('size')
            args=[self.state,active,lit(int(search)),bb.vector([it]),pos,size,*params]
            for id in targets:
                dest=bb if mode!='0' else bb.branch(eq(field(active,0),lit(int(id))))
                v=dest.bind(call('mode'+id,*args));append(dest,p,v)
        each(b,s,one);return finish(b,p)

    def dispatch_mode(self,id):
        m=self.unit.find(f"mode[@id='{id}']")
        need(m is not None,'missing template mode')
        b=self.helper('mode'+id,['state','active','search','item','pos','size','params','tunnel'])
        args=list(map(reg,['item','pos','size','params','tunnel']))
        start=b.bind(lit(0))
        after=b.branch(eq(reg('search'),lit(1)));after.set(start,field(reg('active'),1))
        for i,rule in enumerate(m):
            allowed=op('le',start,lit(i))
            importing=b.bind(lit(1))
            if any(n.get('search')=='2' for n in self.unit.iter('apply_templates')):
                imported=b.branch(eq(reg('search'),lit(2)));imported.set(importing,lit(0))
                for j,caller in enumerate(m):
                    if int(caller.get('lowest'))<=int(rule.get('precedence'))<int(caller.get('precedence')):
                        imported.branch(eq(field(reg('active'),1),lit(j+1))).set(importing,lit(1))
            eligible=b.branch(both(allowed,importing))
            active=eligible.record([lit(int(id)),lit(i+1)])
            test=self.invoke(eligible,rule.get('match'),[args[0]],active)
            hit=eligible.branch(self.truth(eligible,test))
            if m.get('multipleFail')=='1':
                for rival in m[i+1:]:
                    if rival.get('precedence')!=rule.get('precedence') or rival.get('priority')!=rule.get('priority'):break
                    conflict=self.truth(hit,self.invoke(hit,rival.get('match'),[args[0]],active))
                    hit.branch(conflict).bind(op('fail',self.error_number('XTDE0540')))
            result(hit,self.invoke(hit,rule.get('template'),args,active))
        active=b.record([lit(int(id)),lit(len(m))])
        result(b,self.invoke(b,m.get('builtin'),args,active))

    def apply_arities(self):
        if not (getattr(self,'uses_apply',False) or any(key[:2]==('fn','apply') for key in self.native_refs)):
            return set()
        # Argument conversions may introduce adapters whose public arities
        # are already present in the checked signatures.
        return {1, *(int(self.fns[id].get('arity')) for id in self.closures),
                *(key[2] for key in self.native_refs), *(count for _,count in self.adapters.values()),
                *(len(sig.findall('parameter')) for sig in self.unit.findall('signature'))}

    def prepare_callbacks(self, ready):
        # Lower a callable body before sealing invokeN. Calling a builtin
        # through a function item can reach another module, whose body may
        # introduce more callbacks, conversions and invocation arities.
        arities=self.invocations | self.apply_arities()
        for length in self.flexible_calls:
            arities.update(range(length+1))
        def wrapper(target,arity):
            ready.add(target)
            params=['a'+str(i) for i in range(arity)]
            return self.helper('callable'+str(target),['state','active','closure',*params]),list(map(reg,params))
        before=len(ready)
        for id in sorted(self.closures):
            target=int(id)
            f=self.fns[id];arity=int(f.get('arity'))
            if arity not in arities or target in ready:continue
            body,args=wrapper(target,arity)
            params=f.find('parameters')
            need(len(params)==arity,'unavailable higher-order signature')
            converted=[self.type_test(node('coerce',**p.attrib),body,arg) for p,arg in zip(params,args)]
            captured=[field(reg('closure'),i+1) for i in range(len(f[0]))]
            result(body,self.invoke(body,id,[*converted,*captured]))
        for key,target in list(self.native_refs.items()):
            ns,name,arity,default=key
            if arity not in arities or target in ready:continue
            body,args=wrapper(target,arity)
            signature=self.unit.find(f"signature[@id='{self.native_types.get(key)}']")
            if signature is not None:
                params=signature.findall('parameter')
                need(len(params)==arity,'registered function arity mismatch')
                args=[self.type_test(node('coerce',**p.attrib),body,arg) for p,arg in zip(params,args)]
            elif ns=='math':
                converted=[]
                for i,arg in enumerate(args):
                    typ='numeric' if name=='pow' and i==1 else 'double'
                    optional=i==0 and name!='atan2'
                    converted.append(self.type_test(node('coerce',type=typ,occurrence='3' if optional else '2'),body,arg))
                args=converted
            result(body,self.builtin(ns,name,args,body,default))
        return len(ready)!=before

    def dispatch_calls(self):
        counts=self.apply_arities()
        if counts:
            b=self.helper('applyArguments',['state','active','item','args'])
            item,args=reg('item'),reg('args');arity=b.bind(call('functionArity',item))
            require(b,op('le',arity,read(args)),'FOAP0001')
            for count in sorted(counts):
                self.invocations.add(count);hit=b.branch(eq(arity,lit(count)))
                members=[element(args,lit(i)) for i in range(count)]
                result(hit,call('invoke'+str(count),self.state,reg('active'),item,*members))
            result(b,fail('XPTY0004'))
        seen=set()
        flexible=set()
        while self.invocations-seen or self.flexible_calls-flexible:
            if self.flexible_calls-flexible:
                length=min(self.flexible_calls-flexible);flexible.add(length)
                params=['a'+str(i) for i in range(length)]
                b=self.helper('callback'+str(length),['state','active','item',*params])
                item=reg('item');arity=b.bind(call('functionArity',item))
                for count in range(length+1):
                    self.invocations.add(count)
                    hit=b.branch(eq(arity,lit(count)))
                    result(hit,call('invoke'+str(count),self.state,reg('active'),item,*map(reg,params[:count])))
                result(b,fail('XPTY0004'))
                continue
            arity=min(self.invocations-seen);seen.add(arity)
            params=['a'+str(i) for i in range(arity)];args=list(map(reg,params))
            b=self.helper('invoke'+str(arity),['state','active','item',*params]);it=reg('item')
            if arity==1:
                yes=b.branch(either(eq(read(it),lit(ARRAY)),eq(read(it),lit(MAP))))
                result(yes,call('lookupOne',it,single(yes,args[0]),lit(1)))
            clo=typed(b,it,CLOSURE)
            targets=[int(id) for id in sorted(self.closures) if int(self.fns[id].get('arity'))==arity]
            targets.extend(target for key,target in self.native_refs.items() if key[2]==arity)
            for target in targets:
                hit=b.branch(eq(read(clo),lit(target)))
                result(hit,call('callable'+str(target),self.state,reg('active'),clo,*args))
            result(b,fail('XPTY0004'))

        for target,arity in self.adapters.values():
            if arity not in seen:continue
            f=self.program.find(f"function[@name='invoke{arity}']")
            terminal=f[-1];f.remove(terminal)
            block=Block(f,integer_annotations=self.integer_annotations,record_annotations=self.record_annotations)
            original=data(reg('item'))
            hit=block.branch(eq(read(original),lit(target)))
            result(hit,call('adapt'+str(target),self.state,reg('active'),data(original),
                            *[reg('a'+str(i)) for i in range(arity)]))
            f.append(terminal)
        b=self.helper('closureSignature',['closure'])
        signatures=[(int(id),self.fns[id].get('type')) for id in self.closures]
        signatures.extend((target,self.native_types.get(key)) for key,target in self.native_refs.items())
        signatures.extend((target,typ) for typ,(target,_) in self.adapters.items())
        for target,typ in signatures:
            if typ and typ.startswith('signature-'):
                result(b.branch(eq(read(reg('closure')),lit(target))),lit(int(typ.split('-')[1])))
        result(b,lit(0))
        b=self.helper('functionArity',['item']);it=reg('item')
        result(b.branch(either(eq(read(it),lit(ARRAY)),eq(read(it),lit(MAP)))),lit(1))
        closure=typed(b,it,CLOSURE)
        for id in sorted(self.closures):
            result(b.branch(eq(read(closure),lit(int(id)))),lit(int(self.fns[id].get('arity'))))
        for target,count in self.adapters.values():
            result(b.branch(eq(read(closure),lit(target))),lit(count))
        for (_,_,count,_),target in self.native_refs.items():
            result(b.branch(eq(read(closure),lit(target))),lit(count))
        result(b,fail('XPTY0004'))

        if getattr(self,'uses_function_name',False):
            from .function_names import register
            register(self)

    def node_description(self,b,parts,source=None,flags=None,any_type=None):
        if (self.id_marks or self.annotation_slot) and len(parts)==9:parts.append(lit(0))  # namespace bindings
        if self.id_marks:
            parts.append(field(source,10) if source is not None else (flags if flags is not None else lit(0)))
        if self.annotation_slot:
            if any_type is None:any_type=field(source,self.annotation_slot) if source is not None else lit(0)
            parts.append(any_type)
        return b.record(parts)

    def new_tree(self,b,own=False,base=None):
        fields=[self.empty]
        if self.observes_namespaces or self.observes_base:
            fields.append(lit(int(own)))
        if self.observes_base:
            fields.append(base if base is not None else self.empty_string)
        return b.record(fields)

    def document(self,b,src):
        # Reconstruct identity, parent and document order once from the public
        # element/attribute tape. Node fields: kind, rank, parent, past-end,
        # local name, URI and string value. This boundary has no text events.
        tree=self.new_tree(b);nodes=builder(b);mapped=vector_space(b,read(src))
        def create(bb,kind,parent,name,uri,text):
            rank=bb.bind(read(nodes))
            d=self.node_description(bb,[lit(kind),rank,parent,add1(rank),name,uri,text,tree,self.empty_string])
            it=box(bb,NODE,d);push(bb,nodes,it);return it
        root=create(b,DOC,lit(0),self.empty_string,self.empty_string,self.empty_string)
        def entry(bb,row,i):
            parent=bb.bind(root);idx=bb.bind(read(row))
            # The input codec promises no topology; enforce back references.
            require(bb,op('le',idx,i))
            bb.branch(idx).set(parent,read(mapped,idx))
            it=create(bb,ELEM,parent,field(row,3),field(row,2),self.empty_string)
            bb.write(mapped,add1(i),it)
            def attribute(cc,a,j):create(cc,ATTR,it,field(a,1),read(a),field(a,2))
            each(bb,field(row,4),attribute)
        each(b,src,entry)
        def end(bb,row,i):
            last=bb.bind(field(row,1));require(bb,both(op('gt',last,i),op('le',last,read(src))))
            stop=bb.bind(read(nodes));bb.branch(op('lt',last,read(src))).set(stop,field(data(element(mapped,last)),1))
            bb.write(data(element(mapped,i)),lit(3),stop)
        each(b,src,end)
        b.write(data(root),lit(3),read(nodes));b.write(tree,lit(0),finish(b,nodes));b.write(self.state,lit(0),read(tree))
        return b.vector([root])

    def codec(self,b,direction,t,v):
        key=(direction,t)
        if key not in self.codecs:
            symbol='convert'+str(len(self.codecs));self.codecs[key]=symbol
            fn=self.helper(symbol,['state','input'])
            method=self.pack_body if direction=='in' else self.unpack_body
            result(fn,method(fn,t,reg('input')))
        return b.bind(call(self.codecs[key],self.state,v))

    def frozen(self,t,v):
        def ptr(p):return int(p.get('value'))
        def item(k,payload):return self.atomic_constant(k,payload)
        if t in ('u32','string','bool'):
            k={'u32':INT,'string':STR,'bool':BOOL}[t]
            it=item(k,ptr(self.lower.constant(t,v)))
        elif t.startswith(('array:','seq:')):
            members=[self.frozen(t.split(':',1)[1],x) for x in v]
            if t.startswith('seq:'):
                return self.constant_words([self.lower.words[ptr(s)-1] for s in members])
            it=item(ARRAY,ptr(self.constant_words(list(map(ptr,members)))))
        else:
            fields=self.lower.records[t];need(set(fields)==set(v),'static record mismatch '+t)
            entries=[self.struct([ptr(self.string_key(key)),ptr(self.frozen(typ,v[key]))]) for key,typ in fields.items()]
            it=item(MAP,ptr(self.constant_words(list(map(ptr,entries)))))
        return self.constant_words([ptr(it)])

    def pack(self,b,t,v):return self.codec(b,'in',t,v)
    def unpack(self,b,t,v):return self.codec(b,'out',t,v)

    def node_tape(self,b,src):
        fields=list(self.lower.records.get('Node',{}).items())
        base=[('kind','u32'),('parent','u32'),('last','u32'),('name','string'),('uri','string'),('value','string')]
        has_prefix=('prefix','string') in fields
        has_base=('baseUri','string') in fields
        has_ids=('idFlags','u32') in fields
        expected=base+([('prefix','string')] if has_prefix else [])+([('baseUri','string')] if has_base else [])+([('idFlags','u32')] if has_ids else [])
        need(fields==expected,'invalid Node boundary')
        origin=None
        if has_base and self.observes_base:
            require(b,read(src))
            origin=field(element(src,lit(0)),fields.index(('baseUri','string')))
        return self.read_node_tape(b,src,has_prefix,True,True,origin,len(fields)-1 if has_ids else None)

    def read_node_tape(self,b,src,has_prefix,set_context,prepare_source=False,base=None,id_field=None):
        require(b,read(src));tree=self.new_tree(b,base=base);items=vector_space(b,read(src))
        def row(bb,r,i):
            kind=bb.bind(read(r));parent=bb.bind(field(r,1));end=bb.bind(field(r,2))
            require(bb,both(op('le',kind,lit(NAMESPACE)),both(op('gt',end,i),op('le',end,read(src)))))
            root=bb.branch(op('not',i))
            require(root,both(eq(kind,lit(DOC)),both(eq(parent,lit(0)),eq(end,read(src)))))
            other=root.child(node('else'));require(other,both(nonzero(parent),op('le',parent,i)))
            other.set(parent,read(items,parent));require(other,op('le',end,field(data(parent),3)))
            flags=field(r,id_field) if id_field is not None else lit(0)
            if id_field is not None:require(bb,op('le',flags,lit(3)))
            d=self.node_description(bb,[kind,i,parent,end,field(r,3),field(r,4),field(r,5),tree,
                                        field(r,6) if has_prefix else self.empty_string],flags=flags)
            bb.write(items,add1(i),box(bb,NODE,d))
        each(b,src,row)
        if prepare_source:
            from .source_whitespace import prepare
            items=prepare(self,b,items,self.unit.findall('space-rule'))
        b.write(tree,lit(0),items)
        if set_context:b.write(self.state,lit(0),items)
        return b.vector([element(items,lit(0))])

    def pack_body(self,b,t,v):
        if t.startswith('map:'):
            raw=b.bind(op('map-entries',v))
            pairs=builder(b)
            def import_entry(bb,entry,i):
                key=box(bb,STR,read(entry))
                self.add_pair(bb,pairs,key,self.pack(bb,t[4:],data(entry)))
            each(b,raw,import_entry)
            return value(b,MAP,finish(b,pairs))
        if t=='f32':return value(b,FLOAT,op('fp-calc',lit(1),lit(13),v,lit(0)))
        if t=='f64':return value(b,DOUBLE,op('fp-calc',lit(0),lit(8),v,lit(0)))
        if t in ('u32','string','bool'):return value(b,{'u32':INT,'string':STR,'bool':BOOL}[t],v)
        if t.startswith(('array:','seq:')):
            p=vector_space(b,read(v))
            def one(bb,it,i):
                x=self.pack(bb,t.split(':',1)[1],it)
                bb.write(p,add1(i),x if t.startswith('array:') else single(bb,x))
            each(b,v,one)
            return p if t.startswith('seq:') else value(b,ARRAY,p)
        pairs=[]
        for i,(name,typ) in enumerate(self.lower.records[t].items()):
            pairs.append(b.record([self.string_key(name),self.pack(b,typ,field(v,i))]))
        return value(b,MAP,b.vector(pairs))

    def unpack_body(self,b,t,s):
        if t.startswith('seq:'):
            p=builder(b)
            each(b,s,lambda bb,it,i:push(bb,p,self.unpack(bb,t[4:],bb.vector([it]))))
            return finish(b,p)
        it=single(b,s)
        if t.startswith('map:'):
            pairs=typed(b,it,MAP);entries=vector_space(b,read(pairs))
            def export_entry(bb,entry,i):
                key=typed(bb,read(entry),STR)
                payload=self.unpack(bb,t[4:],data(entry))
                bb.write(entries,add1(i),bb.record([key,payload]))
            each(b,pairs,export_entry)
            return b.bind(op('map-create',entries))
        if t.startswith('array:'):
            arr=typed(b,it,ARRAY);p=vector_space(b,read(arr))
            each(b,arr,lambda bb,member,i:bb.write(p,add1(i),self.unpack(bb,t[6:],member)))
            return p
        if t=='f32':return op('fp-calc',lit(1),lit(14),typed(b,it,FLOAT),lit(0))
        if t=='f64':return typed(b,it,DOUBLE)
        if t in ('u32','string','bool'):return typed(b,it,{'u32':INT,'string':STR,'bool':BOOL}[t])
        if t in self.lower.elements:
            d=typed(b,it,NODE)
            require(b,both(eq(read(d),lit(ELEM)),both(call('string_eq',field(d,4),self.string(self.lower.elements[t])),
                                                      op('not',read(field(d,5))))))
            fields=[]
            for name,typ in self.lower.records[t].items():
                require(b,lit(int(typ=='string')))
                selected=self.step(node('step',axis='attribute',type='attribute',name=name,uri=''),b,it)
                fields.append(field(data(single(b,selected)),6))
            return b.record(fields)
        typed(b,it,MAP);fields=[]
        for name,typ in self.lower.records[t].items():
            field_value=b.bind(call('lookupOne',it,self.string_key(name),lit(0)))
            fields.append(self.unpack(b,typ,field_value))
        return b.record(fields)

    @staticmethod
    def returns_binding(n):
        if n.tag!='let':return False
        body=n[1]
        return (body.tag in ('atom','coerce','treat') and len(body)==1 and body[0].tag=='slot'
                and body[0].get('id')==n.get('slot'))

    def tail(self,n,env,b,id,params,outer,checks=()):
        self.kinds.add(n.tag)
        # Repeated result checks introduced by ANF are idempotent. Keep one
        # on the exit edge of a self tail call. Preserve other continuations.
        if self.returns_binding(n) and n[0] not in self.range_producers:
            suffix=(n[1],) if n[1].tag!='atom' else ()
            return self.tail(n[0],env,b,id,params,outer,suffix+checks)
        if n.tag=='let':
            return self.tail(n[1],self.bind_local(n,env,b),b,id,params,outer,checks)
        if n.tag=='global_read':
            self.global_value(b,n.get('global'))
            return self.tail(n[0],env,b,id,params,outer,checks)
        if n.tag=='conditional':
            yes=b.branch(self.truth(b,self.atom(n[0],env,b)))
            self.tail(n[1],env,yes,id,params,outer,checks)
            self.tail(n[2],env,yes.child(node('else')),id,params,outer,checks)
            return
        if n.tag=='static_call' and n.get('function')==id and checks==outer and len(n)==len(params):
            values=[b.bind(self.atom(x,env,b)) for x in n]
            for p,v in zip(params,values):b.set(reg(p),v)
            b.body.append(node('continue'));return
        value=self.expr(n,env,b)
        for check in checks:value=self.type_test(check,b,value)
        result(b,value)

    def numeric_features(self,inputs,types,ret,sheet):
        # Folded global initializers frequently parse XML at build time. Their
        # operations must not force a numeric runtime into the residual app.
        from .standard_modules import providers
        modes={m.get('id'):m for m in self.unit.findall('mode')}
        pending=[self.fns['1'],*inputs,*self.unit.findall('choice'),*self.unit.findall('signature'),*self.unit.findall('entry-type'),*self.unit.findall('member-type')]
        seen=set();nodes=[]
        type_definitions={n.get('id'):n for n in self.unit if n.get('id','').startswith(n.tag+'-')}
        while pending:
            root=pending.pop()
            if root in seen:continue
            seen.add(root)
            for n in root.iter():
                nodes.append(n)
                if n.get('type') in type_definitions:pending.append(type_definitions[n.get('type')])
                if 'namespace' in n.attrib:
                    for _,key in providers(n):
                        if key in self.standard:pending.append(self.fns[self.standard[key]])
                if n.get('function') in self.fns:pending.append(self.fns[n.get('function')])
                if n.tag=='const':pending.append(self.cs[n.get('id')])
                if n.tag=='global' and n.get('id') in self.static_values:pending.append(self.static_values[n.get('id')])
                if n.tag=='global-ref':pending.append(self.gs[n.get('id')])
                if n.tag=='global_read':pending.append(self.gs[n.get('global')])
                if (n.tag=='global' and n.get('id') not in self.static_values and n.get('id') not in self.folded_ids and
                    n.get('id') not in self.input_ids and n.get('initializer') in self.fns):
                    pending.append(self.fns[n.get('initializer')])
                if n.tag=='apply_templates':
                    pending.extend(modes.values() if n.get('mode')=='0' else [modes[n.get('mode')]])
                if n.tag=='mode':pending.append(self.fns[n.get('builtin')])
                if n.tag=='rule':pending.extend([self.fns[n.get('match')],self.fns[n.get('template')]])
        boundary=set();pending=[*types,ret]
        while pending:
            t=pending.pop().split(':')[-1]
            if t not in boundary:
                boundary.add(t);pending.extend(self.lower.records.get(t,{}).values())
        from .error_details import observed
        self.needs_document_options=any(n.get('builtin') in ('doc','doc-available','parse-xml','parse-xml-fragment') for n in nodes)
        self.uses_document_pool=any(n.get('builtin') in ('doc','document-uri') for n in nodes)
        catches=[n for n in nodes if n.tag=='catch']
        details=any(observed(self,c) for c in catches)
        wild=any(len(test.attrib)==1 for c in catches for test in c.findall('test'))
        reserved=len(self.gs)+int(self.uses_document_pool)
        stateful={'key-index','key-normalize','accumulator-values','accumulator-scope',
                  'accumulator-link','accumulator-original','scoped-source-documents'}
        self.key_slot=reserved+1 if any(n.get('builtin') in stateful for n in nodes) else 0
        self.error_slot=reserved+bool(self.key_slot)+1 if details or wild else 0
        self.location_slot=self.error_slot+1 if details else 0
        self.observes_base=any(n.get('builtin',n.get('name'))=='base-uri' and n.get('namespace')=='fn' for n in nodes)
        self.observes_namespaces=any(n.tag=='namespace_constructor' or n.get('axis')=='namespace' or n.get('builtin') in
                                     ('in-scope-prefixes','in-scope-namespaces','namespace-uri-for-prefix','resolve-QName') for n in nodes)
        self.jnodes=any(n.get('builtin') in ('jtree','members','of-members','jvalue','jkey') or
                        (n.tag=='map' and int(n.get('flags',0)) & 2) or n.tag=='step' for n in nodes)
        self.untyped=sheet or any(n.get('builtin') in ('doc','parse-xml','parse-xml-fragment') or n.tag in ('step','element_constructor','attribute_constructor','text_constructor',
                                            'document_constructor','untypedAtomic') or
                                  n.get('type') in ('document','untypedAtomic') for n in nodes)
        self.floats=(self.untyped or bool(boundary & {'f32','f64'}) or
                     any(n.tag in ('float','double') or n.get('type') in ('float','double','numeric') or
                         n.get('builtin',n.get('name')) in ('number','parse-json','json-doc','highest','lowest') or n.get('namespace')=='xs' and n.get('name') in ('float','double','numeric') or n.get('namespace')=='math' or
                         n.tag=='qname' and n.get('uri')=='http://www.w3.org/2005/xpath-functions/math'
                         for n in nodes))
        self.calendars=('calendar-internal','calendar-value',6) in self.standard
        self.durations=('duration-internal','duration-value',3) in self.standard
        from .identifiers import NAMES as identifying
        self.id_marks=any(n.get('builtin') in identifying for n in nodes)
        self.annotation_slot=(10+int(self.id_marks) if any('annotationMask' in n.attrib for n in self.unit.iter()) else 0)
        self.binary_atoms=any(n.get('builtin',n.get('name')) in ('unparsed-binary','collation-key') or n.tag in ('hexBinary','base64Binary') or n.get('namespace')=='xs' and n.get('name') in ('hexBinary','base64Binary') or n.get('type') in ('hexBinary','base64Binary') for n in nodes)
        self.record_annotations=any(n.get('type','').startswith('record-type-') for n in nodes)
        self.integer_annotations=any(n.get('type') in INTEGER_TYPES or n.get('namespace')=='xs' and n.get('name') in INTEGER_TYPES for n in nodes)

    def compile(self,signature,sheet=False,folded=None,source_binding='auto',argument=None):
        for m in [self.unit,*self.unit.findall('module')]:
            need(m.get('collation','') in ('',*COLLATIONS),'unsupported default collation')
        symbol,types,ret=signature;need(len(types)==1,'checked unit expects one input boundary')
        settings={(p.get('uri',''),p.get('name')):p.find('supplied') for p in self.unit.findall('static-param')}
        names={idx:(g.get('variableUri',''),g.get('variable')) for idx,g in self.gs.items()}
        self.static_values={idx:settings[key] for idx,key in names.items() if settings.get(key) is not None}
        inputs=[g for idx,g in self.gs.items() if names[idx] not in settings and
                (g.get('external')=='1' or g.get('parameter')=='1')]
        if argument is not None:
            def expanded(g):
                return 'Q{'+g.get('variableUri','')+'}'+g.get('variable','')
            name=argument if argument.startswith('Q{') else 'Q{}'+argument
            inputs=[g for g in inputs if expanded(g)==name]
            need(len(inputs)==1,'input variable must name a declared external variable: '+argument)
        document_input=sheet and types[0] in ('array:Node','array:Element')
        if source_binding=='source':need(document_input,'principal source needs a document tape')
        if source_binding in ('source','none'):
            # Parameter binding and the principal context are independent.
            inputs=[]
        self.input_ids={g.get('id') for g in inputs}
        self.folded_ids={g.get('id'):folded[(g.get('variableUri'),g.get('variable'))] for g in self.gs.values()
                         if folded and (g.get('variableUri'),g.get('variable')) in folded}
        self.numeric_features(inputs,types,ret,sheet)
        if self.binary_atoms:
            from .binary_atoms import register as binary_helpers
            binary_helpers(self)
        self.helpers()
        from .integers import new as integer_helpers
        integer_helpers(self)
        from .decimals import register, rounding
        if self.floats:
            from .floats import register as floating_helpers
            floating_helpers(self)
            if self.untyped:
                from .floats import general_operand
                general_operand(self)
        register(self);rounding(self)
        b=self.helper(symbol,['input'])
        # Use register "state" in the wrapper as well as in every callee.
        state=b.record([self.empty]+[lit(0) for _ in range(len(self.gs)+int(self.uses_document_pool)+bool(self.key_slot)+bool(self.error_slot)+bool(self.location_slot))])
        b.body.append(node('let',state,name='state'))
        for id,(typ,v) in self.folded_ids.items():
            b.write(self.state,lit(int(id)),self.frozen(typ,v))
        context=lit(0)
        def document(t,argument):
            if t=='array:Node':return self.node_tape(b,argument)
            need(t=='array:Element' and list(self.lower.records.get('Element',{}).items())==
                 [('parent','u32'),('last','u32'),('uri','string'),('name','string'),('attrs','array:Attribute')]
                 and list(self.lower.records.get('Attribute',{}).items())==[('uri','string'),('name','string'),('value','string')],
                 'invalid document tape layout')
            return self.document(b,argument)
        bindings=[]
        if len(inputs)==1:bindings.append((inputs[0],types[0],reg('input')))
        elif inputs:
            fields=self.lower.records.get(types[0],{})
            need(set(fields)=={g.get('variable') for g in inputs} and len(fields)==len(inputs),
                 'multiple external values require one input record with a field for each distinct local name')
            for g in inputs:
                key=g.get('variable');bindings.append((g,fields[key],field(reg('input'),list(fields).index(key))))
        for g,t,arg in bindings:
            if g.get('type')=='document':
                seq=document(t,arg)
                if sheet:context=seq
            else:seq=self.pack(b,t,arg)
            seq=self.type_test(node('treat',**{k:v for k,v in g.attrib.items()
                                               if k in ('type','occurrence')}),b,seq)
            b.write(self.state,lit(int(g.get('id'))),seq)
        if document_input and not inputs and source_binding!='none':
            context=document(types[0],reg('input'))
        if sheet and source_binding!='none' and context.tag=='literal' and any(n.tag=='apply_templates' for n in self.fns['1'].iter()):
            context=self.document(b,self.empty)
        if context.tag!='literal' and self.fns['1'].get('item')!='0':
            # SXML's evaluator binds the first unnamed global to the initial
            # focus. Global initializers may run later, inside another template.
            g=next((g for g in self.gs.values() if 'variable' not in g.attrib),None)
            if g is not None:
                constraint=node('treat',type=g.get('type'),occurrence=g.get('occurrence'))
                b.write(self.state,lit(int(g.get('id'))),self.type_test(constraint,b,context))
        self.fn('1')
        f=self.fns['1'];focus=[context if key=='item' else value(b,INT,lit(1)) if context.tag!='literal' else lit(0)
                               for key in ('item','position','size') if f.get(key)!='0']
        out=b.bind(call('proc1',self.state,b.record([lit(1),lit(0)]),*focus));result(b,self.unpack(b,ret,out))
        done_modes=set()
        ready=set()
        while True:
            if not self.todo and not self.modes-done_modes:
                if self.prepare_callbacks(ready):continue
                break
            if not self.todo:
                id=sorted(self.modes-done_modes)[0];done_modes.add(id);self.dispatch_mode(id);continue
            id,symbol,fixed=self.todo.pop();f=self.fns[id];self.module=int(f.get('module','0'))
            slots=[str(i+1) for i in range(int(f.get('arity'))+len(f[0]))]
            if id=='1':slots.extend(f.get(k) for k in ('item','position','size') if f.get(k)!='0')
            fixed_slots={slots[i]:lit(pointer) for i,pointer in fixed}
            live=[slot for slot in slots if slot not in fixed_slots]
            names=['p'+i for i in live];b=self.helper(symbol,['state','active',*names])
            env={s:reg(p) for s,p in zip(live,names)}
            env.update(fixed_slots)
            self.current_function=f
            if any(n.get('function')==id for n in f[1].iter('static_call')):
                outer=[];root=f[1]
                while self.returns_binding(root):
                    if root[1].tag!='atom':outer.insert(0,root[1])
                    root=root[0]
                body=b.child(node('while',lit(1)))
                self.tail(f[1],env,body,id,names,tuple(outer))
                result(b,lit(0))
            else:result(b,self.expr(f[1],env,b))
        from .document_reads import finish_choices
        finish_choices(self)
        self.dispatch_calls()
        if getattr(self,"uses_deep_equal",False):
            from .deep_equal import closure_helper
            closure_helper(self)
        b=self.helper('foldForCollation',['text','mode'])
        if self.unicode_collation:
            from .library import case_text
            unicode=b.branch(eq(reg('mode'),lit(2)));result(unicode,case_text(self,unicode,reg('text'),'lower-case'))
        result(b,call('asciiFold',reg('text')))

        if self.error_slot:
            from .error_details import register as register_errors
            register_errors(self)

        if getattr(self,'uses_error_qname',False):
            b=self.helper('errorQName',['q']);q=reg('q')
            for label,code in self.errors.items():
                uri,local=label[2:].rsplit('}',1) if label.startswith('Q{') else (ERROR_URI,label)
                named=both(call('string_eq',read(q),self.string(local)),call('string_eq',data(q),self.string(uri)))
                result(b.branch(named),lit(code))
            # Distinct from all statically catchable codes, still matches catch *.
            result(b,lit(max(self.errors.values())+1))

    def construct(self,n,env,b):
        # Build a fresh tree. Content nodes are copied, including their
        # attributes. A node handle and its parent never change after return.
        flags=int(n.get('flags'));xslt=bool(flags&8)
        bindings=tuple((a.get('prefix'),a.get('uri')) for a in n.findall('binding'))
        need(not (flags & ~(1|2|4|8|128|256)) and len(bindings)==int(n.get('namespaces')),
             'unsupported construction flags or missing namespace bindings')
        kind={'element_constructor':ELEM,'attribute_constructor':ATTR,'text_constructor':TEXT,'document_constructor':DOC}[n.tag]
        name=uri=prefix=self.empty_string
        if n[0].tag!='absent':
            from .lexical_qnames import checked_name,construction_name,scope
            seq=self.atom(n[0],env,b)
            role='element' if kind==ELEM else 'attribute'
            const=self.cs[n[0].get('id')] if n[0].tag=='const' else None
            if const is not None and len(const)==1 and const[0].tag=='qname':
                q=data(element(seq,lit(0)))
            else:q=construction_name(self,b,seq,scope(self,n),role)
            q=checked_name(self,b,q,role)
            name,uri,prefix=read(q),data(q),field(q,2)
        raw=self.atom(n[1],env,b) if n[1].tag!='absent' else self.empty
        enclosing=self.enclosing_namespaces
        if kind==ELEM and not xslt:self.enclosing_namespaces=(*enclosing,*bindings)
        try:content=self.expr(n[2],env,b) if len(n)>2 and n[2].tag!='binding' else self.empty
        finally:self.enclosing_namespaces=enclosing
        if not self.observes_namespaces:bindings=()
        base=self.static_base(n) if self.observes_base and kind in (DOC,ELEM) else ''
        def build(block,local,namespace,raw,items,prefix):
            text=self.empty_string
            if kind in (TEXT,ATTR):
                from .leaf_nodes import joined_text
                atoms=block.bind(call('atomizeSeq',raw))
                if kind==TEXT:result(block.branch(op('not',read(atoms))),self.empty)
                text=joined_text(self,block,atoms)
                if kind==ATTR:
                    xml_id=both(call('string_eq',local,self.string('id')),
                                call('string_eq',namespace,self.string('http://www.w3.org/XML/1998/namespace')))
                    block.branch(xml_id).set(text,call('normalize',text))
            return self.assemble(block,kind,xslt,local,namespace,text,items,prefix,bindings=bindings,
                                 preserve=(flags & 1)==0,inherit=(flags & 2)==0,own=bool(flags & 128),base=self.string(base),
                                 keep_types=bool(flags&4),typed_element=bool(flags&4 and not flags&256))
        return self.operation(b,('construct',kind,flags,bindings,base),[name,uri,raw,content,prefix],build)

    def assemble(self,b,kind,xslt,name,uri,text,content,prefix=None,namespace_source=None,bindings=(),preserve=True,inherit=True,own=False,base=None,property_source=None,keep_types=False,typed_element=False):
        tree=self.new_tree(b,own,base);buf=builder(b)
        parts=[lit(kind),lit(0),lit(0),lit(1),name,uri,text,tree,self.empty_string if prefix is None else prefix]
        if self.observes_namespaces:parts.append(lit(0))
        annotation=None if property_source is not None and keep_types else lit(int(kind==ELEM and typed_element))
        desc=self.node_description(b,parts,source=property_source,any_type=annotation)
        root=box(b,NODE,desc);push(b,buf,root)
        if kind==ELEM and self.observes_namespaces:
            from .namespaces import register
            register(self)
            def declare(bb,p,u):
                bb.bind(call('declareNamespace',buf,root,tree,p,u))
            if namespace_source is not None:
                namespaces=self.step(node('step',axis='namespace',type='namespace'),b,namespace_source)
                each(b,namespaces,lambda bb,it,i:declare(bb,field(data(it),4),field(data(it),6)))
            declare(b,self.string('xml'),self.string('http://www.w3.org/XML/1998/namespace'))
            for p,u in bindings:declare(b,self.string(p),self.string(u))
            declare(b,self.empty_string if prefix is None else prefix,uri)
        if kind in (DOC,ELEM):
            chars=builder(b);pending=builder(b);child_seen=b.bind(lit(0))
            atomic=b.bind(lit(0));flat=builder(b);b.bind(call('contentItems',flat,content))
            def flush(bb):
                present=bb.branch(read(pending));joined=finish(present,pending)
                rank=present.bind(read(buf))
                d=self.node_description(present,[lit(TEXT),rank,root,add1(rank),self.empty_string,self.empty_string,joined,tree,self.empty_string])
                push(present,buf,box(present,NODE,d));append(present,chars,joined)
                present.write(pending,lit(0),lit(0));present.write(pending,lit(1),lit(0));present.write(pending,lit(2),lit(0))
                present.set(child_seen,lit(1))
            def add(bb,it,i):
                scalar=bb.branch(op('ne',read(it),lit(NODE)))
                push(scalar.branch(atomic),pending,lit(32));scalar.set(atomic,lit(1))
                append(scalar,pending,scalar.bind(call('itemText',it)))
                nd=scalar.child(node('else'));nd.set(atomic,lit(0))
                d=nd.bind(data(it));typ=nd.bind(read(d))
                txt=nd.branch(eq(typ,lit(TEXT)));append(txt,pending,field(d,6))
                bb=txt.child(node('else'));flush(bb)
                skip=bb.bind(lit(0));attr=bb.branch(eq(typ,lit(ATTR)))
                require(attr,lit(int(kind==ELEM)),'XTDE0420' if xslt else 'XPTY0004')
                require(attr,op('not',child_seen),'XTDE0410' if xslt else 'XQTY0024')
                if kind==ELEM and self.observes_namespaces:
                    named=attr.branch(read(field(d,8)));declare(named,field(d,8),field(d,5))
                link=attr.bind(data(buf))
                loop=attr.child(node('while',link))
                prev=loop.bind(data(read(link)))
                same=both(eq(read(prev),lit(ATTR)),both(call('string_eq',field(prev,4),field(d,4)),call('string_eq',field(prev,5),field(d,5))))
                if xslt:
                    duplicate=loop.branch(same);duplicate.write(prev,lit(6),field(d,6));duplicate.set(skip,lit(1))
                    duplicate.body.append(node('break'))
                else:require(loop,op('not',same),'XQDY0025')
                loop.set(link,data(link))
                other=attr.child(node('else'))
                if self.observes_namespaces:
                    ns=other.branch(eq(typ,lit(NAMESPACE)))
                    require(ns,lit(int(kind==ELEM)),'XTDE0420' if xslt else 'XPTY0004')
                    require(ns,op('not',child_seen),'XTDE0410' if xslt else 'XQTY0024')
                    if kind==ELEM:
                        from .namespaces import content as add_namespace
                        add_namespace(self,ns,buf,root,tree,d)
                    ns.set(skip,lit(1))
                    other=ns.child(node('else'))
                other.set(child_seen,lit(1))
                contributes=other.branch(eq(typ,lit(ELEM)));append(contributes,chars,field(d,6))
                bb=bb.branch(op('not',skip))
                if self.observes_namespaces:
                    from .namespaces import register_copy
                    register_copy(self)
                    bb.bind(call('appendNamespaceCopy',buf,tree,root,it,lit(int(preserve)),lit(int(inherit)),lit(int(keep_types))))
                    return
                original=bb.bind(field(d,1));span=bb.bind(op('sub',field(d,3),original))
                src=bb.bind(read(field(d,7)));copy=vector_space(bb,span);base=bb.bind(read(buf))
                def clone(cc,j):
                    old=cc.bind(data(element(src,op('add',original,j))))
                    parent=cc.bind(root);inner=cc.branch(j)
                    offset=op('sub',field(data(field(old,2)),1),original)
                    inner.set(parent,element(copy,offset))
                    end=op('add',base,op('sub',field(old,3),original))
                    cloned=box(cc,NODE,self.node_description(cc,[read(old),op('add',base,j),parent,end,field(old,4),field(old,5),field(old,6),tree,field(old,8)],source=old,any_type=None if keep_types else lit(0)))
                    cc.write(copy,add1(j),cloned);push(cc,buf,cloned)
                bb.loop(span,clone)
            each(b,finish(b,flat),add);flush(b)
            b.write(desc,lit(6),finish(b,chars))
        b.write(desc,lit(3),read(buf));b.write(tree,lit(0),finish(b,buf))
        return b.vector([root])
