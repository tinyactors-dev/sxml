"""Find parameters whose values can configure a compile-time specialization."""
from .static_strings import known

# Argument positions at which a known value can change the emitted program.
# Propagate that demand through local bindings and through direct function calls.
CONFIGURATION = {
    ('fn', 'matches'): (1, 2), ('fn', 'tokenize'): (1, 2),
    ('fn', 'matching-segments'): (1, 2), ('fn', 'analyze-string'): (1, 2),
    ('xslt-private', 'analyze-segments'): (1, 2), ('fn', 'replace'): (1, 3),
    ('fn', 'regex'): (0, 1), ('fn', 'parse-xml'): (0,), ('fn', 'parse-xml-fragment'): (0,),
    ('fn', 'doc'): (0,), ('fn', 'doc-available'): (0,), ('fn','json-doc'): (0,),
    ('fn', 'unparsed-text'): (0,1), ('fn', 'unparsed-text-lines'): (0,1),
    ('fn', 'unparsed-text-available'): (0,1), ('fn','unparsed-binary'): (0,),
    ('fn', 'csv-doc'): (0,),
    ('fn', 'function-lookup'): (0, 1), ('fn', 'op'): (0,),
}


def demands(functions):
    direct = {}
    calls = {}
    for idx, f in functions.items():
        body = f[1]
        arity = int(f.get('arity')) + len(f[0])
        bindings = {n.get('slot'): n[0] for n in body.iter('let')}
        memo = {}
        def origins(expr):
            found = set()
            pending = [s.get('id') for s in expr.iter('slot')]
            seen = set()
            while pending:
                slot = pending.pop()
                if slot in seen:
                    continue
                seen.add(slot)
                if slot in memo:
                    found.update(memo[slot])
                elif slot in bindings:
                    pending.extend(s.get('id') for s in bindings[slot].iter('slot'))
                elif 1 <= int(slot) <= arity:
                    found.add(int(slot) - 1)
            if expr.tag == 'slot':
                memo[expr.get('id')] = found
            return found
        direct[idx] = set()
        calls[idx] = []
        for n in body.iter('static_call'):
            if callee := n.get('function'):
                calls[idx].append((callee, [origins(arg) for arg in n]))
            else:
                for i in CONFIGURATION.get((n.get('namespace'), n.get('builtin')), ()):
                    if i < len(n):
                        direct[idx].update(origins(n[i]))
    changed = True
    while changed:
        changed = False
        for idx, edges in calls.items():
            size = len(direct[idx])
            for callee, arguments in edges:
                for i in tuple(direct[callee]):
                    direct[idx].update(arguments[i])
            changed |= size != len(direct[idx])
    # Do not clone around a recursive cycle until its parameters have proved
    # invariant. Acyclic call sites admit any finite set of configurations.
    def recursive(idx):
        pending = [callee for callee, _ in calls[idx]]
        seen = set()
        while pending:
            callee = pending.pop()
            if callee == idx:
                return True
            if callee not in seen:
                seen.add(callee)
                pending.extend(next_id for next_id, _ in calls[callee])
        return False
    return {idx: sorted(slots) for idx, slots in direct.items() if slots and not recursive(idx)}


def bindings(c, idx, operands):
    selected = []
    for i in c.static_parameters.get(idx, ()):
        items = known(c, operands[i])
        if items is not None and (len(items) == 0 or len(items) == 1 and
                                   items[0].tag in ('string','integer','qname','boolean','hexBinary','base64Binary')):
            selected.append((i, int(operands[i].get('value'))))
    return tuple(selected)
