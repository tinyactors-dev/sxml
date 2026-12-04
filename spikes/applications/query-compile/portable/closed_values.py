"""Closed XQuery expressions for scalar values sent to the build-time processor."""
from base64 import b64encode
from .stylesheet_parameters import quote


def atom(x):
    typ=x.tag
    if typ in ('string','anyURI','untypedAtomic'):
        return 'xs:'+typ+'('+quote(bytes.fromhex(x.get('hex')).decode())+')'
    if typ=='boolean':return 'true()' if x.get('value')=='1' else 'false()'
    if typ in ('decimal','integer'):
        return 'xs:'+typ+'('+quote(x.get('value'))+')'
    if typ in ('hexBinary','base64Binary'):
        raw=bytes.fromhex(x.get('hex'))
        lexical=raw.hex() if typ=='hexBinary' else b64encode(raw).decode()
        return 'xs:'+typ+'('+quote(lexical)+')'
    if typ=='qname':
        prefix=x.get('prefix','')
        return 'QName('+quote(x.get('uri',''))+','+quote((prefix+':' if prefix else '')+x.get('name'))+')'
    return None
