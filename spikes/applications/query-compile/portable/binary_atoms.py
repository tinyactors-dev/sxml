"""Binary atomic values share immutable octets. Lexical conversion uses the word IR."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import (BASE64, HEX, add1, both, box, builder, data, each, either, eq,
                       finish, push, result)

ZERO,ONE=lit(0),lit(1)


def closed_cast(c,b,typ,operand):
    from base64 import b64decode,b64encode
    from binascii import unhexlify
    from .static_strings import known
    items=known(c,operand)
    if items is None or len(items)!=1:return None
    x=items[0]
    if x.tag in ('hexBinary','base64Binary'):
        raw=bytes.fromhex(x.get('hex'))
    elif x.tag in ('string','untypedAtomic'):
        text=bytes.fromhex(x.get('hex')).decode().strip(' \t\r\n')
        try:
            if typ=='hexBinary':
                raw=unhexlify(text)
            else:
                text=text.translate(dict.fromkeys(map(ord,' \t\r\n')))
                raw=b64decode(text,validate=True)
                if b64encode(raw).decode()!=text:raise ValueError()
        except ValueError:
            b.bind(op('fail',c.error_number('FORG0001')))
            return c.empty
    else:return None
    return c.const_seq(node('constant',node(typ,hex=raw.hex())))


def register(c):
    for hex_mode,label in ((True,'Hex'),(False,'Base64')):
        bits=4 if hex_mode else 6
        radix=2**bits
        alphabet='0123456789ABCDEF' if hex_mode else 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/'
        digits=c.string(alphabet)
        decode=[255]*128
        for i,ch in enumerate(alphabet):
            decode[ord(ch)]=i
            if hex_mode:decode[ord(ch.lower())]=i
        table=c.constant_words(decode)
        b=c.helper('parse'+label,['text'])
        text=b.bind(call('normalize',reg('text')))
        remaining=b.bind(ZERO);buffer=b.bind(ZERO);out=builder(b)
        padding=b.bind(ZERO)
        def consume(bb,ch,i):
            if not hex_mode:
                bb=bb.branch(op('ne',ch,lit(32)))
                pad=bb.branch(eq(ch,lit(61)));pad.set(padding,add1(padding))
                bb=pad.child(node('else'))
                result(bb.branch(padding),ZERO)
            result(bb.branch(op('ge',ch,lit(128))),ZERO)
            digit=bb.bind(element(table,ch));result(bb.branch(eq(digit,lit(255))),ZERO)
            bb.set(buffer,op('add',op('mul',buffer,lit(radix)),digit))
            bb.set(remaining,op('add',remaining,lit(bits)))
            if hex_mode:
                full=bb.branch(eq(remaining,lit(8)))
                push(full,out,buffer);full.set(buffer,ZERO);full.set(remaining,ZERO)
            else:
                for n in (8,10,12):
                    full=bb.branch(eq(remaining,lit(n)))
                    divisor=lit(2**(n-8))
                    push(full,out,op('div',buffer,divisor));full.set(buffer,op('mod',buffer,divisor))
                    full.set(remaining,lit(n-8))
        each(b,text,consume)
        if hex_mode:result(b.branch(remaining),ZERO)
        else:
            # One trailing octet leaves four unused bits and two padding
            # characters. Two octets leave two bits and one padding character.
            valid=either(both(eq(remaining,ZERO),eq(padding,ZERO)),
                         either(both(eq(remaining,lit(4)),eq(padding,lit(2))),
                                both(eq(remaining,lit(2)),eq(padding,ONE))))
            result(b.branch(op('not',both(valid,eq(buffer,ZERO)))),ZERO)
        result(b,box(b,HEX if hex_mode else BASE64,finish(b,out)))

        b=c.helper('format'+label,['bytes']);src=reg('bytes');out=builder(b)
        if hex_mode:
            def encode(bb,ch,i):
                push(bb,out,element(digits,op('div',ch,lit(16))))
                push(bb,out,element(digits,op('mod',ch,lit(16))))
            each(b,src,encode)
        else:
            i=b.bind(ZERO)
            loop=b.child(node('while',op('lt',i,read(src))))
            first=loop.bind(element(src,i));loop.set(i,add1(i))
            push(loop,out,element(digits,op('div',first,lit(4))))
            head=loop.bind(op('mul',op('mod',first,lit(4)),lit(16)))
            end=loop.branch(eq(i,read(src)))
            push(end,out,element(digits,head));push(end,out,lit(61));push(end,out,lit(61));end.body.append(node('break'))
            second=loop.bind(element(src,i));loop.set(i,add1(i))
            push(loop,out,element(digits,op('add',head,op('div',second,lit(16)))))
            head=loop.bind(op('mul',op('mod',second,lit(16)),lit(4)))
            end=loop.branch(eq(i,read(src)))
            push(end,out,element(digits,head));push(end,out,lit(61));end.body.append(node('break'))
            third=loop.bind(element(src,i));loop.set(i,add1(i))
            push(loop,out,element(digits,op('add',head,op('div',third,lit(64)))))
            push(loop,out,element(digits,op('mod',third,lit(64))))
        result(b,finish(b,out))
