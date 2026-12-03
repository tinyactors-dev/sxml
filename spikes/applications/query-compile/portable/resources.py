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
from .semantic import BOOL, STR, URI, data, eq, field, result, single, value


TEXT_READS = ('unparsed-text','unparsed-text-lines','unparsed-text-available','unparsed-binary','csv-doc')


class EmbeddedResources:
    def __init__(self,app,interface):
        self.root=app.parent.resolve()
        self.base=app.as_uri()
        self.aliases={}
        self.results={}
        self.documents={}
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

    def document(self,uri,path):
        if uri not in self.documents:
            if not path.is_file():
                self.documents[uri]={'error':'FODC0002'}
            else:
                literal='"'+uri.replace('&','&amp;').replace('"','""')+'"'
                query=Path(__file__).with_name('static-document.xq').read_text()
                query+='serialize(try {map{"tree":local:row(doc('+literal+'),true())}} catch * {map{"error":local-name-from-QName($err:code)}},{"method":"json"})'
                from .static_documents import project_document
                self.documents[uri]=project_document(query,{uri:path,**self.aliases})
        return self.documents[uri]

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
    parsed=c.assets.document(uri,asset)
    if name=='doc-available':return value(b,BOOL,lit(int('tree' in parsed)))
    if 'error' in parsed:return b.bind(op('fail',c.error_number(parsed['error'])))
    if uri not in c.document_loaders:
        symbol='loadDocument'+str(len(c.document_loaders));c.document_loaders[uri]=symbol
        fn=c.helper(symbol,['state']);pool=field(c.state,len(c.gs)+1)
        key=c.string(uri);entry=fn.bind(pool)
        loop=fn.child(node('while',entry))
        result(loop.branch(eq(data(entry),key)),field(entry,2));loop.set(entry,read(entry))
        seq=materialize(c,fn,parsed['tree'],prepare_source=True,base=uri)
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
    if path is None and name in TEXT_READS:
        return unavailable(c,b,name)
    need(path is not None,'resource '+repr(href)+' requires a packaged local file or a resource binding')
    if name in ('doc','doc-available') and len(args)==1:
        return document(c,b,name,urljoin(base,href),path)
    encoding=None
    if len(args)==2 and name not in ('json-doc','csv-doc'):
        encoding=constant(args[1])
        if encoding is None:return None
    seq=embedded_text(c,b,name,path,encoding)
    if name in ('json-doc','csv-doc'):
        parser='parse-csv' if name=='csv-doc' else 'parse-json'
        return c.builtin('fn',parser,[seq,*args[1:]],b)
    return seq


def unavailable(c,b,name):
    if name=='unparsed-text-available':return value(b,BOOL,lit(0))
    return b.bind(op('fail',c.error_number('FOUT1170')))


def embedded_text(c,b,name,path,encoding):
    reader='unparsed-text' if name in ('csv-doc','json-doc') else name
    raw=c.assets.read(reader,path,encoding)
    if 'error' in raw:return b.bind(op('fail',c.error_number(raw['error'])))
    if name=='unparsed-text-available':return value(b,BOOL,lit(int(raw['values'][0])))
    if name=='unparsed-binary':
        atoms=[node('base64Binary',hex=base64.b64decode(v,validate=True).hex()) for v in raw['values']]
    else:atoms=[node('string',hex=v.encode().hex()) for v in raw['values']]
    return c.const_seq(node('constant',*atoms))


def packaged_text(c,b,name,args,base):
    reader='unparsed-text' if name=='csv-doc' else name
    def select(block,href):
        absent=block.branch(op('not',read(href)))
        result(absent,value(absent,BOOL,lit(0)) if reader=='unparsed-text-available' else c.empty)
        if c.assets.aliases:
            absolute=c.invoke(block,c.standard['uri-internal','text-resource-uri',2],
                              [href,value(block,STR,c.string(base))],active=lit(0))
            valid=block.branch(read(absolute))
            uri=valid.bind(data(element(absolute,lit(0))))
            for key,path in c.assets.aliases.items():
                match=valid.branch(call('string_eq',uri,c.string(key)))
                result(match,embedded_text(c,match,reader,path,None))
        return unavailable(c,block,reader)
    text=c.operation(b,('packaged-text',reader,base),args[:1],select)
    if name=='csv-doc':
        return c.builtin('fn','parse-csv',[text,*args[1:]],b)
    return text
