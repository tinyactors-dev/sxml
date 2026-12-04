"""Specialize closed XML parsing with the build's SXML parser and resource table."""
import json
from pathlib import Path
import subprocess
import tempfile
from .ir import op
from .static_strings import known
from .stylesheet_parameters import quote

def project_document(query,bindings):
    frontend=Path(__file__).parents[1]/'build/frontend'
    with tempfile.TemporaryDirectory() as tmp:
        src=Path(tmp)/'document.xq'
        src.write_text(query)
        args=[frontend,src,'--project-document']
        for name,file in bindings.items():
            if file.is_file():args.extend([name,file])
        return json.loads(subprocess.check_output(args))


def project_result(expr,bindings,base=''):
    source=Path(__file__).with_name('static-document.xq').read_text()
    prolog=('declare base-uri '+quote(base)+';\n') if base else ''
    query=prolog+source+'serialize(try {'+expr+'} catch * {map{"error":local-name-from-QName($err:code)}},{"method":"json"})'
    return project_document(query,bindings)


def specialize(c,b,form,args,base):
    from .document_reads import options_literal
    from .closed_values import atom
    items=known(c,args[0])
    if items is None:return None
    if not len(items):return c.empty
    if len(items)!=1:return None
    src=atom(items[0])
    if src is None:return None
    options='{}' if len(args)==1 else options_literal(c,args[1])
    if options is None:return None
    # The parser owns encodings, external entity resolution, validation and
    # base URI assignment. Only the projected tree crosses into the artifact.
    key=(form,src,options,base)
    if key not in c.assets.documents:
        expr=('let $d:='+form+'('+src+','+options+') return '
              'map{"tree":local:row($d,true()),"base":string(base-uri($d))}')
        c.assets.documents[key]=project_result(expr,c.assets.aliases,base)
    doc=c.assets.documents[key]
    if 'error' in doc:return b.bind(op('fail',c.error_number(doc['error'])))
    return materialize(c,b,doc['tree'],base=doc['base'])


def materialize(c,b,tree,prepare_source=False,base=''):
    rows=[]
    def visit(row,parent):
        kind,name,uri,text,prefix,children,*marks=row
        index=len(rows);rows.append(None)
        for child in children:visit(child,index+1)
        strings=[int(c.string(s).get('value')) for s in (name,uri,text,prefix)]
        rows[index]=int(c.struct([kind,parent,len(rows),*strings,marks[0] if marks else 0]).get('value'))
    visit(tree,0)
    tape=c.constant_words(rows)
    # Only the node descriptions are static. Every evaluation gets fresh node identities.
    origin=c.string(base) if c.observes_base else c.empty_string
    return c.operation(b,('literal-document',prepare_source),[tape,origin],
                       lambda bb,s,uri:c.read_node_tape(bb,s,True,False,prepare_source,uri,7))
