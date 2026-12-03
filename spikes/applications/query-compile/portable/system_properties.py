"""Project SXML's shared system property table onto the compiled application profile."""
from xml.etree import ElementTree as E
from .ir import call, op, read
from .semantic import STR, data, result, single, value

XSLT = 'http://www.w3.org/1999/XSL/Transform'
# Capabilities of the grounded, closed-world application ABI. Other optional
# functions and processor plugins default to absent in the frontend table.
ABSENT = {'schema-aware','is-schema-aware','accepts-typed-data','supports-xinclude',
          'supports-streaming','supports-dynamic-evaluation'}


def properties(c):
    for row in c.unit.find('system-properties'):
        fn, xsl = row.get('fn'), row.get('xslt')
        if row.get('boolean') is not None:
            enabled = row.get('boolean')=='1' and fn not in ABSENT and xsl not in ABSENT
            yield fn, xsl, 'yes' if enabled else 'no', E.Element('boolean',value=str(int(enabled)))
        elif row.get('decimal') is not None:
            text = row.get('decimal')
            yield fn, xsl, text, E.Element('decimal',value=text)
        else:
            text = row.get('string')
            yield fn, xsl, text, E.Element('string',hex=text.encode().hex())


def lower(c,b,name,args,context):
    rows = list(properties(c))
    if name=='system-property':
        from .stylesheet_keys import key_name
        qname = key_name(c,b,args[0],context,'XTDE1390')
        def lookup(bb, seq):
            q = data(single(bb,seq))
            empty = value(bb, STR, c.empty_string)
            result(bb.branch(op('not',call('string_eq',data(q),c.string(XSLT)))),empty)
            for _, local, text, _ in rows:
                if local:
                    found = bb.branch(call('string_eq',read(q),c.string(local)))
                    result(found,value(found,STR,c.string(text)))
            return empty
        return c.operation(b,('system-property-value',),[qname],lookup)
    seq = E.Element('sequence')
    if name=='available-system-properties':
        for _, local, _, _ in rows:
            if local:E.SubElement(seq,'qname',name=local,uri=XSLT,prefix='xsl')
    else:
        mapping = E.SubElement(seq,'map')
        for fn, xsl, _, atom in rows:
            for local, uri in ((fn,''),(xsl,XSLT)):
                if not local or uri and not context:continue
                pair = E.SubElement(mapping,'entry')
                E.SubElement(E.SubElement(pair,'key'),'qname',name=local,uri=uri)
                E.SubElement(pair,'value').append(atom)
    return c.const_seq(seq)
