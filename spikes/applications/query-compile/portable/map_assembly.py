"""Generate persistent map:build and map:merge with left-to-right duplicate handling."""
from .ir import call, lit, node, op, read
from .semantic import (ARRAY, CLOSURE, INT, MAP, STR, add1, append, builder, data, each,
                       either, eq, xs_string, finish, push, require, single, typed, value)
from .traversal import callback

FIRST, LAST, COMBINE, REJECT, FUNCTION = range(5)
ZERO=lit(0)


def assemble(c, name, args, b):
    merge = name=='merge'
    policy=b.bind(lit(FIRST if merge else COMBINE))
    combiner=b.bind(ZERO)
    options=args[1 if merge else 3] if len(args)==(2 if merge else 4) else None
    if options is not None:
        given=b.branch(read(options))
        table=typed(given,single(given,options),MAP)
        slot=given.bind(call('mapSlot',table,c.string_key('duplicates')))
        present=given.branch(slot)
        option=present.bind(data(read(table,slot)))
        supplied=present.branch(read(option))
        require(supplied,eq(read(option),lit(1)),'FOJS0005')
        it=single(supplied,option);kind=read(it)
        fn=supplied.branch(either(eq(kind,lit(CLOSURE)),either(eq(kind,lit(MAP)),eq(kind,lit(ARRAY)))))
        require(fn,op('le',call('functionArity',it),lit(2)))
        fn.set(combiner,it);fn.set(policy,lit(FUNCTION))
        text=fn.child(node('else'))
        require(text,xs_string(kind),'FOJS0005')
        text.set(policy,lit(5))
        for spelling,mode in [('use-first',FIRST),('use-any',FIRST),('use-last',LAST),
                              ('combine',COMBINE),('reject',REJECT)]:
            text.branch(call('string_eq',data(it),c.string(spelling))).set(policy,lit(mode))
        require(text,op('lt',policy,lit(5)),'FOJS0005')

    # Each entry owns a private value builder in combine mode. Appending a
    # repeated key does not copy an ever-growing prefix or mutate the input.
    from .map_index import register
    register(c)
    entries=builder(b);index=b.record([ZERO,ZERO,ZERO])
    def insert(bb,key,seq):
        slot=bb.bind(call('mapAssemblySlot',index,entries,key));entry=bb.bind(read(slot))
        found=bb.branch(entry)
        require(found,op('ne',policy,lit(REJECT)),'FOJS0003')
        last=found.branch(eq(policy,lit(LAST)))
        last.write(entry,ZERO,key);last.write(entry,lit(1),seq)
        combined=found.branch(eq(policy,lit(COMBINE)))
        append(combined,data(entry),seq);combined.write(entry,ZERO,key)
        if options is not None:
            custom=found.branch(eq(policy,lit(FUNCTION)))
            replacement=callback(c,custom,combiner,[data(entry),seq])
            custom.write(entry,ZERO,key);custom.write(entry,lit(1),replacement)
        missing=found.child(node('else'))
        payload=missing.bind(seq)
        joining=missing.branch(eq(policy,lit(COMBINE)))
        joining.set(payload,builder(joining));append(joining,payload,seq)
        pair=missing.record([key,payload]);push(missing,entries,pair);missing.write(slot,ZERO,pair)

    # An unmodified input map retains its XDM record annotation.
    candidate=b.bind(ZERO) if merge and c.record_annotations else None
    def consume(bb,it,i):
        if merge:
            pairs=typed(bb,it,MAP)
            if candidate is not None:
                present=bb.branch(read(pairs))
                first=present.branch(op('not',read(entries)));first.set(candidate,it)
                later=first.child(node('else'))
                later.branch(op('ne',policy,lit(FIRST))).set(candidate,ZERO)
            each(bb,pairs,lambda inner,pair,j:insert(inner,read(pair),data(pair)))
        else:
            item=bb.vector([it]);position=value(bb,INT,add1(i))
            def project(arg):
                v=bb.bind(item)
                if len(args)>arg:
                    yes=bb.branch(read(args[arg]))
                    yes.set(v,callback(c,yes,single(yes,args[arg]),[item,position]))
                return v
            keys=bb.bind(call('atomizeSeq',project(1)));payload=project(2)
            each(bb,keys,lambda inner,key,j:insert(inner,key,payload))

    each(b,args[0],consume)
    pairs=finish(b,entries)
    combine=b.branch(eq(policy,lit(COMBINE)))
    each(combine,pairs,lambda bb,entry,i:bb.write(entry,lit(1),finish(bb,data(entry))))
    if candidate is None:return value(b,MAP,pairs)
    same=b.bind(ZERO)
    present=b.branch(candidate)
    present.set(same,eq(read(pairs),read(data(candidate))))
    output=b.bind(ZERO)
    reused=b.branch(same);reused.set(output,reused.vector([candidate]))
    fresh=reused.child(node('else'));fresh.set(output,value(fresh,MAP,pairs))
    return output
