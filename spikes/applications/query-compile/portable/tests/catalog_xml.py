"""Compare serialized QT4 XML fragments against live XDM nodes without a target serializer."""
from xml.parsers import expat

from check import xq

COLLATION='http://www.w3.org/2005/xpath-functions/collation/codepoint'


def xml_tokens(raw, ignore_prefixes):
    # The wrapper lets Expat read a sequence containing multiple elements and text.
    # A declaration with an encoding belongs to a complete external document.
    raw = raw.removeprefix(b'\xef\xbb\xbf')
    document = raw.startswith((b'<?xml ',b'<?xml\t',b'<?xml\n',b'<?xml\r'))
    source = raw if document else b'<fragment>'+raw+b'</fragment>'
    parser = expat.ParserCreate(namespace_separator='\x1f')
    parser.namespace_prefixes = True
    depth = 0 if document else -1
    tokens = []
    pending = []
    scopes = [{}]
    declarations = []

    def name(lexical):
        parts = lexical.split('\x1f')
        uri, local = ('',parts[0]) if len(parts)==1 else parts[:2]
        prefix = parts[2] if len(parts)==3 and not ignore_prefixes else ''
        return uri, local, prefix

    def flush():
        if pending:
            tokens.extend((str(depth+1),'T',''.join(pending)))
            pending.clear()

    def start(lexical, attributes):
        nonlocal depth
        flush()
        depth += 1
        scope=scopes[-1].copy()
        for prefix,uri in declarations:
            if uri:scope[prefix]=uri
            else:scope.pop(prefix,None)
        scopes.append(scope)
        declarations.clear()
        if not depth:return
        tokens.extend((str(depth),'E',*name(lexical)))
        if not ignore_prefixes:
            tokens.append(str(len(scope)))
            for prefix,uri in sorted(scope.items()):tokens.extend((prefix,uri))
        tokens.append(str(len(attributes)))
        for key,value in sorted(attributes.items(),key=lambda pair:name(pair[0])[:2]):
            tokens.extend((*name(key),value))

    def end(_):
        nonlocal depth
        flush()
        depth -= 1
        scopes.pop()

    def leaf(kind,*parts):
        flush()
        tokens.extend((str(depth+1),kind,*parts))

    def doctype(*_):
        raise ValueError('expected XML requires DTD processing')

    def namespace(prefix,uri):
        if prefix!='xml':declarations.append((prefix or '',uri))
    parser.StartNamespaceDeclHandler=namespace
    parser.StartElementHandler=start
    parser.EndElementHandler=end
    parser.CharacterDataHandler=pending.append
    parser.CommentHandler=lambda value:leaf('C',value)
    parser.ProcessingInstructionHandler=lambda target,value:leaf('P',target,value)
    parser.StartDoctypeDeclHandler=doctype
    try:parser.Parse(source,True)
    except expat.ExpatError as exc:raise ValueError('expected XML fragment needs an external parser configuration') from exc
    return tokens


def assertion(expect,directory,document=None):
    try:
        raw=(directory/expect.get('file')).read_bytes() if expect.get('file') else (expect.text or '').encode()
    except OSError as exc:
        raise ValueError('missing expected XML file') from exc
    ignore=expect.get('ignore-prefixes') in ('true','1')
    expected=xml_tokens(raw,ignore)
    def name(var):
        prefix='""' if ignore else f'string(prefix-from-QName(node-name({var})))'
        return f'string(namespace-uri({var})),local-name({var}),{prefix}'
    namespaces='' if ignore else f'''
        let $prefixes:=sort(in-scope-prefixes($n)[. ne "xml"],"{COLLATION}")
        return (string(count($prefixes)), for $p in $prefixes return ($p,string(namespace-uri-for-prefix($p,$n)))),'''
    root=document or '(document {$result})'
    actual=f'''for $n in {root}/descendant::node()
        return (string(count($n/ancestor::node())),
            if ($n instance of element()) then ("E",{name('$n')},{namespaces}string(count($n/@*)),
                for $a in sort($n/@*,"{COLLATION}",function($a){{(string(namespace-uri($a)),local-name($a))}})
                return ({name('$a')},string($a)))
            else if ($n instance of text()) then ("T",string($n))
            else if ($n instance of comment()) then ("C",string($n))
            else if ($n instance of processing-instruction()) then ("P",local-name($n),string($n))
            else error())'''
    return 'deep-equal(('+actual+'),('+','.join(map(xq,expected))+'),"'+COLLATION+'")'
