"""Generate observable XQuery catch values from per-evaluation error state."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import ERROR_URI, INT, MAP, QNAME, STR, builder, data, field, finish, push, result, single, typed, value


def catch_body(c,clause):
    # XSLT inserts pure lookups for every standard catch variable.
    body=clause[-1]
    while body.tag=='let' and body[0].tag=='lookup':
        lookup=body[0]
        if (len(lookup)!=2 or lookup[0].tag!='slot' or lookup[0].get('id')!=clause.get('slot')
                or lookup[1].tag!='const' or any(x.get('id')==body.get('slot') for x in body[1].iter('slot'))):
            break
        key=c.cs[lookup[1].get('id')]
        if len(key)!=1 or key[0].tag!='string':break
        body=body[1]
    return body


def observed(c,clause):
    return any(x.get('id')==clause.get('slot') for x in catch_body(c,clause).iter('slot'))


def raise_error(c,b,args):
    code=b.bind(lit(c.errors['FOER0000']))
    if args:
        given=b.branch(read(args[0]))
        q=typed(given,single(given,args[0]),QNAME)
        c.uses_error_qname=True
        given.set(code,call('errorQName',q))
    if c.error_slot:
        qname=args[0] if args else c.empty
        descr=c.const_seq(node('constant',node('string',hex='fn:error was called'.encode().hex()))) if len(args)<2 else args[1]
        if len(args)>=2:
            # Empty descriptions are absent from the error map.
            text=b.bind(c.string_of(b,descr));descr=b.bind(c.empty)
            present=b.branch(read(text));present.set(descr,value(present,STR,text))
        payload=args[2] if len(args)>2 else c.empty
        b.write(c.state,lit(c.error_slot),b.record([qname,descr,payload]))
    return b.bind(op('fail',code))


def register(c):
    b=c.helper('caughtQName',['code','payload'])
    explicit=b.branch(reg('payload'));q=read(reg('payload'))
    result(explicit.branch(read(q)),element(q,lit(0)))
    table=[]
    for label,number in sorted(c.errors.items(),key=lambda pair:pair[1]):
        uri,local=label[2:].rsplit('}',1) if label.startswith('Q{') else (ERROR_URI,label)
        prefix='err' if uri==ERROR_URI else ''
        q=c.const_seq(node('constant',node('qname',name=local,uri=uri,prefix=prefix)))
        assert number==100+len(table)
        table.append(int(q.get('value')))
    # An unregistered user-defined code always comes with its original QName.
    index=b.bind(op('sub',reg('code'),lit(100)))
    found=element(c.constant_words(table),index)
    result(b,element(found,lit(0)))

    b=c.helper('caughtDetails',['q','payload','location'])
    pairs=builder(b)
    def add(bb,key,seq):push(bb,pairs,bb.record([c.string_key(key),seq]))
    add(b,'code',b.vector([reg('q')]))
    user=b.branch(reg('payload'))
    for i,key in ((1,'description'),(2,'value')):
        seq=field(reg('payload'),i)
        add(user.branch(read(seq)),key,seq)
    automatic=user.child(node('else'))
    # Other built-in errors can omit the optional description.
    zero=automatic.branch(call('string_eq',read(data(reg('q'))),c.string('FOAR0001')))
    add(zero,'description',value(zero,STR,c.string('division by zero')))
    located=b.branch(reg('location'))
    module=read(reg('location'))
    yes=located.branch(read(module));add(yes,'module',value(yes,STR,module))
    for i,key in ((1,'line-number'),(2,'column-number')):
        number=field(reg('location'),i);yes=located.branch(number)
        add(yes,key,value(yes,INT,number))
    result(b,value(b,MAP,finish(b,pairs)))
