"""Lower document reads against the application's closed resource table."""
from pathlib import Path
from urllib.parse import urljoin
from .ir import call, element, lit, node, op, read
from .semantic import BOOL, STR, data, eq, field, result, value
from .static_documents import materialize, project_document
from .static_strings import known
from .stylesheet_parameters import quote


NAMES = ('doc','doc-available')


def options_literal(c,seq):
    if seq in c.literal_maps:return c.literal_maps[seq]
    items=known(c,seq)
    if items is not None and len(items)==0:return '{}'
    return None


def map_literal(c,keys,values):
    """Retain a closed spelling alongside the normal target representation."""
    pairs=[]
    for key,v in zip(keys,values):
        seq=known(c,v)
        if seq is None:return None
        atoms=[]
        for x in seq:
            if x.tag in ('string','anyURI','untypedAtomic'):
                atoms.append('xs:'+x.tag+'('+quote(bytes.fromhex(x.get('hex')).decode())+')')
            elif x.tag=='boolean':atoms.append('true()' if x.get('value')=='1' else 'false()')
            elif x.tag in ('decimal','integer'):atoms.append('xs:'+x.tag+'('+quote(x.get('value'))+')')
            else:return None
        pairs.append(quote(bytes.fromhex(key[0].get('hex')).decode())+':('+','.join(atoms)+')')
    return 'map{'+','.join(sorted(pairs))+'}' if pairs else '{}'


def projection(assets,expr,files,base=''):
    source=Path(__file__).with_name('static-document.xq').read_text()
    prolog=('declare base-uri '+quote(base)+';\n') if base else ''
    query=prolog+source+'serialize(try {'+expr+'} catch * {map{"error":local-name-from-QName($err:code)}},{"method":"json"})'
    return project_document(query,{**assets.aliases,**files})


def evaluate(c,b,name,uri,path,options,base='',href=None):
    assets=c.assets
    ref=quote(uri if href is None else href)
    files={uri:path} if path else {}
    invocation=name+'('+ref+','+options+')'
    key=(name,uri,options,base if href is not None else '',href)
    if key not in assets.documents:
        expr=('map{"available":'+invocation+'}' if name=='doc-available'
              else 'map{"tree":local:row('+invocation+',true()),"keep":boolean(('+options+')?strip-space = "none")}')
        assets.documents[key]=projection(assets,expr,files,base)
    doc=assets.documents[key]
    if 'error' in doc:return b.bind(op('fail',c.error_number(doc['error'])))
    if name=='doc-available':return value(b,BOOL,lit(int(doc['available'])))
    variant=(uri,options)
    if variant not in c.document_loaders:
        # Different option maps can designate the same underlying XDM node.
        # Ask the processor in a single evaluation, where node identity is stable.
        for (other,settings),loader in list(c.document_loaders.items()):
            if other!=uri:continue
            if c.unit.find('space-rule') is not None and doc['keep']!=c.document_preparation[other,settings]:continue
            same=projection(assets,invocation+' is doc('+ref+','+settings+')',files,base)
            if same is True:
                c.document_loaders[variant]=loader
                break
    c.document_preparation[variant]=doc['keep']
    if variant not in c.document_loaders:
        number=len(c.document_loaders)+1
        symbol='loadDocument'+str(number)
        c.document_loaders[variant]=symbol
        fn=c.helper(symbol,['state'])
        pool=field(c.state,len(c.gs)+1)
        entry=fn.bind(pool)
        loop=fn.child(node('while',entry))
        result(loop.branch(eq(field(entry,3),lit(number))),field(entry,2))
        loop.set(entry,read(entry))
        tree=materialize(c,fn,doc['tree'],prepare_source=not doc['keep'],base=uri)
        fn.write(c.state,lit(len(c.gs)+1),fn.record([pool,c.string(uri),tree,lit(number)]))
        result(fn,tree)
    return b.bind(call(c.document_loaders[variant],c.state))


def lower(c,b,name,args,base):
    options='{}' if len(args)==1 else options_literal(c,args[1])
    if options is None:raise ValueError(name+' requires statically known document options')
    seq=known(c,args[0])
    if seq is not None and len(seq)==0:
        if name=='doc':return c.empty
        return probe_empty(c,b,options)
    if seq is not None and len(seq)==1 and seq[0].tag in ('string','anyURI'):
        href=bytes.fromhex(seq[0].get('hex')).decode()
        try:
            uri=urljoin(base,href)
            path=c.assets.locate(base,href)
        except (ValueError,OSError):
            uri,path=href,None
        if path is not None:c.implicit_documents[uri]=path
        return evaluate(c,b,name,uri,path,options,base,href)
    def select(block,ref):
        absent=block.branch(op('not',read(ref)))
        result(absent,c.empty if name=='doc' else probe_empty(c,absent,options))
        absolute=c.invoke(block,c.standard['uri-internal','text-resource-uri',2],
                          [ref,value(block,STR,c.string(base))],active=lit(0))
        bad=block.branch(op('not',read(absolute)))
        result(bad,unmapped(c,bad,name,options,malformed=True))
        uri=block.bind(data(element(absolute,lit(0))))
        # Fill this block after transitive callees have exposed literal resources.
        choices=node('if',lit(1))
        c.document_choices.append((block.child(choices),uri,name,options))
        return unmapped(c,block,name,options)
    return c.operation(b,('select-document',name,options,base),args[:1],select)


def unmapped(c,b,name,options,malformed=False):
    if name=='doc-available':return probe_empty(c,b,options)
    default='FODC0005' if malformed else 'FODC0002'
    if options=='{}':return op('fail',c.error_number(default))
    href=':/' if malformed else 'urn:sxml:unmapped-document'
    while href in c.assets.aliases:href+='-'
    key=('absent-document',options,href)
    if key not in c.assets.documents:
        c.assets.documents[key]=projection(c.assets,'doc('+quote(href)+','+options+')',{})
    return op('fail',c.error_number(c.assets.documents[key]['error']))


def probe_empty(c,b,options):
    if options!='{}':
        key=('empty-available',options)
        if key not in c.assets.documents:
            c.assets.documents[key]=projection(c.assets,'doc-available((),'+options+')',{})
        answer=c.assets.documents[key]
        if isinstance(answer,dict):return b.bind(op('fail',c.error_number(answer['error'])))
    return value(b,BOOL,lit(0))


def finish_choices(c):
    resources={**c.implicit_documents,**c.assets.aliases} if c.document_choices else {}
    for block,uri,name,options in c.document_choices:
        for key,path in resources.items():
            hit=block.branch(call('string_eq',uri,c.string(key)))
            result(hit,evaluate(c,hit,name,key,path,options))
