"""Encode manifest-supplied typed atomic stylesheet parameters as a closed XDM map."""
import re
from .frontend import need


def quote(text):
    return '"' + text.replace('&','&amp;').replace('"','""').replace('\r','&#13;') + '"'


def expanded(name):
    uri, local = '', name
    if name.startswith('Q{'):
        uri, sep, local = name[2:].partition('}')
        need(sep and '{' not in uri, 'invalid expanded parameter name '+name)
    need(local and ':' not in local, 'use an unprefixed or URI-qualified parameter name')
    return uri, local


def literal_map(rows):
    entries = []
    names = set()
    for row in rows:
        need(row.tag=='static-param' and not len(row) and {'name','value'}<=row.attrib.keys()<=
             {'name','value','as'}, 'invalid static stylesheet parameter')
        uri, local = expanded(row.get('name'))
        need((uri,local) not in names, 'duplicate static parameter '+row.get('name'))
        names.add((uri,local))
        typ = row.get('as','xs:string')
        need(re.fullmatch(r'xs:[A-Za-z][A-Za-z0-9]*',typ), 'expected an XML Schema atomic constructor')
        value = row.get('value')
        if typ=='xs:QName':
            quri, qlocal = expanded(value)
            atom = 'QName('+quote(quri)+','+quote(qlocal)+')'
        else:
            atom = typ+'('+quote(value)+')'
        entries.append('QName('+quote(uri)+','+quote(local)+'): '+atom)
    return 'map{'+', '.join(entries)+'}'
