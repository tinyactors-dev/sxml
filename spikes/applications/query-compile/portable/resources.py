"""Specialize resource reads with build-local files or explicitly bound logical URIs."""
import base64
import json
import os
from pathlib import Path
import subprocess
import tempfile
from urllib.parse import unquote, urljoin, urlsplit

from .frontend import need
from .ir import call, element, lit, node, op, read, reg
from .semantic import BOOL, URI, data, eq, field, result, single, value


class EmbeddedResources:
    def __init__(self,app,interface):
        self.root=app.parent.resolve()
        self.base=app.as_uri()
        self.aliases={}
        self.results={}
        self.documents={}
        self.requires_space_stripping=False
        for binding in interface.findall('resource'):
            need(set(binding.attrib)=={'uri','source'} and not len(binding),'invalid resource declaration')
            uri=urljoin(self.base,binding.get('uri'))
            need(not urlsplit(uri).fragment and uri not in self.aliases and binding.get('source'),'duplicate or empty resource binding')
            self.aliases[uri]=(self.root/binding.get('source')).resolve()

    def locate(self,base,href):
        uri=urljoin(base or self.base,href)
        if uri in self.aliases:return self.aliases[uri]
        parts=urlsplit(uri)
        if parts.scheme=='file' and not parts.netloc and not parts.query and not parts.fragment:
            path=Path(unquote(parts.path)).resolve()
            if path.is_relative_to(self.root):return path
        return None

    def document(self,path):
        if path not in self.documents:
            if path.exists():
                need(b'<!DOCTYPE' not in path.read_bytes().replace(b'\0',b''),'XML resources with a DTD require an explicit DTD resolver')
            literal='"'+path.as_uri().replace('&','&amp;').replace('"','""')+'"'
            query=Path(__file__).with_name('static-document.xq').read_text()
            query+='serialize(try {map{"tree":local:row(doc('+literal+'))}} catch * {map{"error":local-name-from-QName($err:code)}},{"method":"json"})'
            self.documents[path]=self.evaluate(query)
        return self.documents[path]

    @staticmethod
    def evaluate(query):
        with tempfile.TemporaryDirectory() as tmp:
            src=Path(tmp)/'resource.xq';src.write_text(query)
            p=subprocess.run([os.environ.get('SXML','sxml'),'xquery','--method=text',src],capture_output=True,text=True)
            need(p.returncode==0,'resource specialization failed: '+p.stderr.strip())
        return json.loads(p.stdout)

    def read(self,name,path,encoding):
        key=(name,path,encoding)
        if key in self.results:return self.results[key]
        def quote(text):return '"'+text.replace('&','&amp;').replace('"','""').replace('\r','&#13;')+'"'
        args=quote(path.as_uri())
        if encoding is not None:args+=','+quote(encoding)
        expr=name+'('+args+')'
        if name=='unparsed-binary':expr='('+expr+') ! string(.)'
        # SXML supplies its resolver's BOM, encoding, character and newline rules.
        query='serialize(try {map{"values":array{'+expr+'}}} catch * {map{"error":local-name-from-QName($err:code)}},{"method":"json"})'
        self.results[key]=self.evaluate(query)
        return self.results[key]


def document(c,b,name,uri,asset):
    from .static_documents import materialize
    need(not c.assets.requires_space_stripping,'packaged doc() requires stylesheet whitespace preparation')
    parsed=c.assets.document(asset)
    if name=='doc-available':return value(b,BOOL,lit(int('tree' in parsed)))
    if 'error' in parsed:return b.bind(op('fail',c.error_number(parsed['error'])))
    if uri not in c.document_loaders:
        symbol='loadDocument'+str(len(c.document_loaders));c.document_loaders[uri]=symbol
        fn=c.helper(symbol,['state']);pool=field(c.state,len(c.gs)+1)
        key=c.string(uri);entry=fn.bind(pool)
        loop=fn.child(node('while',entry))
        result(loop.branch(eq(data(entry),key)),field(entry,2));loop.set(entry,read(entry))
        seq=materialize(c,fn,parsed['tree'])
        fn.write(c.state,lit(len(c.gs)+1),fn.record([pool,key,seq]))
        result(fn,seq)
    return b.bind(call(c.document_loaders[uri],c.state))


def document_uri(c,b,s):
    out=b.bind(c.empty);supplied=b.branch(read(s));it=single(supplied,s)
    entry=supplied.bind(field(c.state,len(c.gs)+1))
    loop=supplied.child(node('while',entry))
    hit=loop.branch(eq(element(field(entry,2),lit(0)),it))
    hit.set(out,value(hit,URI,data(entry)));hit.body.append(node('break'))
    loop.set(entry,read(entry))
    return out


def specialize(c,b,n,name,args):
    if not c.assets or not args or len(args)>2:return None
    if name in ('doc','doc-available','unparsed-binary') and len(args)!=1:return None
    def constant(arg):
        members=c.known_sequences.get(arg.get('value'))
        if members is not None and len(members)==1 and members[0].tag in ('string','anyURI'):
            return bytes.fromhex(members[0].get('hex')).decode()
        return None
    if args[0].get('value')==c.empty.get('value') and args[0].tag=='literal':
        return value(b,BOOL,lit(0)) if name in ('unparsed-text-available','doc-available') else c.empty
    href=constant(args[0])
    if href is None:return None
    module=int(n.get('module','0')) or c.module
    base=c.modules[module].get('base') or c.assets.base
    path=c.assets.locate(base,href)
    need(path is not None,'resource '+repr(href)+' requires a packaged local file or a resource binding')
    if name in ('doc','doc-available') and len(args)==1:
        return document(c,b,name,urljoin(base,href),path)
    encoding=None
    if len(args)==2 and name!='json-doc':
        encoding=constant(args[1])
        if encoding is None:return None
    read_as='unparsed-text' if name=='json-doc' else name
    raw=c.assets.read(read_as,path,encoding)
    if 'error' in raw:return b.bind(op('fail',c.error_number(raw['error'])))
    if name=='unparsed-text-available':return value(b,BOOL,lit(int(raw['values'][0])))
    if name=='unparsed-binary':
        atoms=[node('base64Binary',hex=base64.b64decode(v,validate=True).hex()) for v in raw['values']]
    else:atoms=[node('string',hex=v.encode().hex()) for v in raw['values']]
    seq=c.const_seq(node('constant',*atoms))
    if name=='json-doc':return c.builtin('fn','parse-json',[seq,*args[1:]],b)
    return seq
