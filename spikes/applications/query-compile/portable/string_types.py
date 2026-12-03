"""XSD string restrictions, with one scalar-vector payload for every subtype."""
from .ir import call, element, lit, node, op, read

# Each interval spans a type and exactly its descendants in the XSD hierarchy.
TYPES={'normalizedString':(18,26),'token':(19,26),'language':(20,20),'NMTOKEN':(21,21),
       'Name':(22,26),'NCName':(23,26),'ID':(24,24),'IDREF':(25,25),'ENTITY':(26,26)}


def name_char(ch,index,kind):
    from .semantic import both,either,eq
    def between(lo,hi):return both(op('ge',ch,lit(lo)),op('le',ch,lit(hi)))
    start=eq(ch,lit(95))
    for lo,hi in ((65,90),(97,122),(0xc0,0xd6),(0xd8,0xf6),(0xf8,0x2ff),(0x370,0x37d),
                  (0x37f,0x1fff),(0x200c,0x200d),(0x2070,0x218f),(0x2c00,0x2fef),(0x3001,0xd7ff),
                  (0xf900,0xfdcf),(0xfdf0,0xfffd),(0x10000,0xeffff)):
        start=either(start,between(lo,hi))
    if kind in ('Name','NMTOKEN'):start=either(start,eq(ch,lit(58)))
    extra=either(between(45,46),either(between(48,57),either(eq(ch,lit(0xb7)),
                either(between(0x300,0x36f),between(0x203f,0x2040)))))
    return either(start,extra if kind=='NMTOKEN' else both(index,extra))


def convert(b,typ,text):
    from .semantic import add1,both,box,each,either,eq,nonzero,vector_space
    tag=TYPES[typ][0]
    if typ=='normalizedString':
        normalized=vector_space(b,read(text))
        def replace(bb,ch,i):
            control=bb.branch(either(eq(ch,lit(13)),both(op('ge',ch,lit(9)),op('le',ch,lit(10)))))
            control.set(ch,lit(32));bb.write(normalized,add1(i),ch)
        each(b,text,replace)
        return box(b,tag,normalized)
    text=b.bind(call('normalize',text))
    if typ=='token':return box(b,tag,text)
    valid=b.bind(nonzero(read(text)))
    if typ=='language':
        # XSD language is [a-zA-Z]{1,8}(-[a-zA-Z0-9]{1,8})*.
        first=b.bind(lit(1));length=b.bind(lit(0))
        def language(bb,ch,i):
            dash=bb.branch(eq(ch,lit(45)));dash.set(valid,both(valid,length))
            dash.set(length,lit(0));dash.set(first,lit(0))
            sub=dash.child(node('else'));sub.set(length,add1(length))
            def between(lo,hi):return both(op('ge',ch,lit(lo)),op('le',ch,lit(hi)))
            alpha=either(between(65,90),between(97,122))
            alnum=either(alpha,both(op('not',first),between(48,57)))
            sub.set(valid,both(valid,both(op('le',length,lit(8)),alnum)))
            bb.branch(op('not',valid)).body.append(node('break'))
        each(b,text,language);b.set(valid,both(valid,length))
    else:
        def check(bb,ch,i):
            bad=bb.branch(op('not',name_char(ch,i,typ)))
            bad.set(valid,lit(0));bad.body.append(node('break'))
        each(b,text,check)
    out=b.bind(lit(0));ok=b.branch(valid);ok.set(out,box(ok,tag,text))
    return out
