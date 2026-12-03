"""Supply the checked frontend with the app's local source module graph."""
from pathlib import Path
import subprocess as sp
from urllib.parse import unquote, urljoin, urlsplit
from xml.etree import ElementTree as E
from .frontend import need, quoted


def resources(frontend,source,ast):
    files={}
    def imports(path,tree):
        for loc in tree.findall(".//module_import/string_literal[@field='location']"):
            uri=urljoin(path.as_uri(),quoted(loc));parts=urlsplit(uri)
            need(parts.scheme=='file' and not parts.netloc,'compiled app requires local module source '+uri)
            if uri not in files:
                child=Path(unquote(parts.path))
                files[uri]=child
                imports(child,E.fromstring(sp.check_output([frontend,child,'--pattern-ast'])))
    imports(source,ast)
    return files


def checked_query(frontend,path,files,kind='query',entry=None,libraries=()):
    args=[frontend,path,'--semantic-'+kind]
    if entry is not None:
        which, name = entry
        uri, local = '', name
        if name.startswith('Q{'):
            uri, sep, local = name[2:].partition('}')
            need(sep and '{' not in uri, 'invalid expanded stylesheet entry name')
        need(local, 'empty stylesheet entry name')
        args[-1]+='-'+which
        args.extend([uri,local])
    args.extend([path.as_uri(),path])
    for uri,file in files.items():args.extend([uri,file])
    for driver in libraries: args.extend(["--link-library",driver])
    return E.fromstring(sp.check_output(args))

def sheet_resources(source):
    x='{http://www.w3.org/1999/XSL/Transform}'
    xmlbase='{http://www.w3.org/XML/1998/namespace}base'
    files={}
    def walk(el,base):
        base=urljoin(base,el.get(xmlbase,''))
        need(el.tag!=x+'evaluate','xsl:evaluate: dynamic evaluation is unsupported for compiled applications')
        if el.tag in (x+'include',x+'import'):
            uri=urljoin(base,el.get('href'));parts=urlsplit(uri)
            need(parts.scheme=='file' and not parts.netloc,'compiled app requires local stylesheet '+uri)
            if uri not in files:
                child=Path(unquote(parts.path));files[uri]=child
                walk(E.parse(child).getroot(),uri)
        for child in el:walk(child,base)
    walk(E.parse(source).getroot(),source.as_uri())
    return files
