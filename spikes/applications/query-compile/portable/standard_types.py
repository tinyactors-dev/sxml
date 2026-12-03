"""Relocate type descriptions referenced by linked, checked XQuery functions."""
from copy import deepcopy
from .frontend import need


def link_types(unit, library, roots):
    kinds = {'record-type','entry-type','member-type','choice','enum','document-test','jnode-test'}
    schemas = {n.get('id'): n for n in library if n.tag in kinds}
    relocated = {}
    next_id = max((int(n.get('id').rsplit('-',1)[1]) for n in unit
                   if n.get('id','').startswith(n.tag+'-')), default=0) + 1
    # Built-in records have one nominal identity across separately checked
    # modules. Structural records compare their fields and private names stay local.
    fn = 'http://www.w3.org/2005/xpath-functions'
    nominal = {n.get('name'): n.get('id') for n in unit.findall('record-type') if n.get('uri') == fn}

    def rewrite(root):
        nonlocal next_id
        for node in root.iter():
            old = node.get('type','')
            if '-' not in old:
                continue
            need(old in schemas, 'compiler library cannot relocate type '+old)
            if old not in relocated:
                schema = schemas[old]
                name = schema.get('name') if schema.tag == 'record-type' and schema.get('uri') == fn else None
                if name in nominal:
                    relocated[old] = nominal[name]
                else:
                    new = schema.tag+'-'+str(next_id)
                    next_id += 1
                    relocated[old] = new
                    if name is not None:
                        nominal[name] = new
                    copied = deepcopy(schema)
                    copied.set('id', new)
                    unit.append(copied)
                    rewrite(copied)
            node.set('type', relocated[old])

    for root in roots:
        rewrite(root)
