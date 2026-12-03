"""Use the build's SXML parser to specialize resource-independent XML literals."""
from functools import lru_cache
import json
import os
from pathlib import Path
import subprocess
import tempfile
from .ir import call
from .semantic import fail

@lru_cache(maxsize=128)
def parsed(executable,form,text):
    source=Path(__file__).with_name('static-document.xq').read_text()
    # Numeric character references preserve carriage returns in the query source.
    literal='"'+text.replace('&','&amp;').replace('"','""').replace('\r','&#13;')+'"'
    source+=f'serialize(try {{ local:row({form}({literal})) }} catch err:FODC0006 {{ "FODC0006" }}, map{{"method":"json"}})'
    with tempfile.TemporaryDirectory() as work:
        query=Path(work)/'document.xq'
        query.write_text(source)
        process=subprocess.run([executable,'xquery','--method=text',query],capture_output=True,text=True)
    if process.returncode:
        raise ValueError('SXML could not specialize the XML literal: '+process.stderr.strip())
    return json.loads(process.stdout)


def specialize(c,b,form,arg,base):
    if arg.tag=='literal' and arg.get('value')==c.empty.get('value'):return c.empty
    known=c.known_sequences.get(arg.get('value'))
    if known is None:return None
    if not len(known):return c.empty
    if len(known)!=1 or known[0].tag!='string':return None
    text=bytes.fromhex(known[0].get('hex')).decode()
    # External DTD resolution can depend on the deployment's base URI or resolver.
    if '<!DOCTYPE' in text:return None
    tree=parsed(os.environ.get('SXML','sxml'),form,text)
    if tree=='FODC0006':return b.bind(fail('FODC0006'))

    return materialize(c,b,tree,base=base)


def materialize(c,b,tree,prepare_source=False,base=''):
    rows=[]
    def visit(row,parent):
        kind,name,uri,text,prefix,children=row
        index=len(rows);rows.append(None)
        for child in children:visit(child,index+1)
        strings=[int(c.string(s).get('value')) for s in (name,uri,text,prefix)]
        rows[index]=int(c.struct([kind,parent,len(rows),*strings]).get('value'))
    visit(tree,0)
    tape=c.constant_words(rows)
    # Only the node descriptions are static. Every evaluation gets fresh node identities.
    origin=c.string(base) if c.observes_base else c.empty_string
    return c.operation(b,('literal-document',prepare_source),[tape,origin],
                       lambda bb,s,uri:c.read_node_tape(bb,s,True,False,prepare_source,uri))
