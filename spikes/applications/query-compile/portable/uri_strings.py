"""Compile XPath percent encoding and decoding over UTF-8 octets."""
from .ir import call, element, lit, node, op, read, reg
from .semantic import STR, add1, both, builder, data, each, either, eq, finish, push, require, result, single, string_kind, value

NAMES = {'encode-for-uri','iri-to-uri','escape-html-uri','decode-from-uri'}
Z, ONE = lit(0), lit(1)


def between(x, low, high):
    return both(op('ge', x, lit(low)), op('le', x, lit(high)))


def octets(c):
    if c.program.find("function[@name='utf8Octets']") is not None: return
    b = c.helper('utf8Octets', ['text'])
    out = builder(b)
    def codepoint(block, cp, index):
        ascii_only = block.branch(op('lt', cp, lit(128)))
        push(ascii_only, out, cp)
        tail = ascii_only.child(node('else'))
        for count, prefix, limit in ((2,192,0x800), (3,224,0x10000), (4,240,0x110000)):
            width = tail.branch(op('lt', cp, lit(limit))) if count < 4 else tail
            push(width, out, op('add', lit(prefix), op('div', cp, lit(64**(count-1)))))
            for power in reversed(range(count-1)):
                digit = op('mod', op('div', cp, lit(64**power)), lit(64))
                push(width, out, op('add', lit(128), digit))
            if count < 4: tail = width.child(node('else'))
    each(b, reg('text'), codepoint)
    result(b, finish(b, out))


def encode(c, b, name, raw):
    safe = {
        'encode-for-uri': 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~',
        'iri-to-uri': ''.join(chr(n) for n in range(32,127) if chr(n) not in '<>" {}|\\^`'),
        'escape-html-uri': ''.join(map(chr, range(32,127))),
    }[name]
    accepted = c.constant_words([int(chr(n) in safe) for n in range(128)])
    hexes = c.string('0123456789ABCDEF')
    out = builder(b)
    def escape(block, byte, i):
        plain = block.branch(both(op('lt', byte, lit(128)), element(accepted, byte)))
        push(plain, out, byte)
        encoded = plain.child(node('else'))
        push(encoded, out, lit(37))
        push(encoded, out, element(hexes, op('div', byte, lit(16))))
        push(encoded, out, element(hexes, op('mod', byte, lit(16))))
    each(b, raw, escape)
    return finish(b, out)


def unescape(c, b, raw):
    # Use 256 to distinguish a broken percent triplet from any UTF-8 octet.
    # SXML consumes up to two further octets on a malformed percent escape.
    digits = c.constant_words([int(chr(i),16) if chr(i) in '0123456789abcdefABCDEF' else 16 for i in range(256)])
    out = builder(b)
    at = b.bind(Z)
    scan = b.child(node('while', op('lt', at, read(raw))))
    ch = scan.bind(element(raw, at))
    scan.set(at, add1(at))
    escaped = scan.branch(eq(ch, lit(37)))
    remaining = escaped.bind(op('sub', read(raw), at))
    pair = escaped.branch(op('ge', remaining, lit(2)))
    a = pair.bind(element(digits, element(raw, at)))
    d = pair.bind(element(digits, element(raw, add1(at))))
    pair.set(at, op('add', at, lit(2)))
    pair.set(ch, lit(256))
    pair.branch(both(op('lt', a, lit(16)), op('lt', d, lit(16)))).set(ch, op('add', op('mul', a, lit(16)), d))
    short = pair.child(node('else'))
    short.set(ch, lit(256))
    short.set(at, read(raw))
    push(scan, out, ch)
    return finish(b, out)


def decode(b, octets):
    out = builder(b)
    at = b.bind(Z)
    scan = b.child(node('while', op('lt', at, read(octets))))
    lead = scan.bind(element(octets, at))
    scan.set(at, add1(at))
    cp = scan.bind(lit(0xfffd))
    scan.branch(between(lead, 1, 127)).set(cp, lead)
    count = scan.bind(Z)
    low, high = scan.bind(lit(128)), scan.bind(lit(191))
    for first, last, n, prefix in ((194,223,1,192),(224,239,2,224),(240,244,3,240)):
        valid = scan.branch(between(lead, first, last))
        valid.set(count, lit(n))
        valid.set(cp, op('sub', lead, lit(prefix)))
    for byte, bound, limit in ((224,low,160),(237,high,159),(240,low,144),(244,high,143)):
        scan.branch(eq(lead, lit(byte))).set(bound, lit(limit))
    # A bad continuation starts the next maximal subpart, so leave it unread.
    tail = scan.child(node('while', count))
    missing = tail.branch(eq(at, read(octets)))
    missing.set(cp, lit(0xfffd))
    missing.body.append(node('break'))
    byte = tail.bind(element(octets, at))
    invalid = tail.branch(either(op('lt', byte, low), op('gt', byte, high)))
    invalid.set(cp, lit(0xfffd))
    invalid.body.append(node('break'))
    tail.set(at, add1(at))
    tail.set(cp, op('add', op('mul', cp, lit(64)), op('sub', byte, lit(128))))
    tail.set(low, lit(128))
    tail.set(high, lit(191))
    tail.set(count, op('sub', count, ONE))
    scan.branch(either(eq(cp, lit(0xfffe)), eq(cp, lit(0xffff)))).set(cp, lit(0xfffd))
    push(scan, out, cp)
    return finish(b, out)


def lower(c, b, name, arg):
    octets(c)
    text = b.bind(c.empty_string)
    present = b.branch(read(arg))
    it = single(present, arg)
    require(present, string_kind(read(it)))
    present.set(text, data(it))
    raw = b.bind(call('utf8Octets', text))
    chars = decode(b, unescape(c, b, raw)) if name == 'decode-from-uri' else encode(c, b, name, raw)
    return value(b, STR, chars)
