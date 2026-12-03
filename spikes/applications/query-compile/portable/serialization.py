"""Specialize fn:serialize when the checked IR proves its options are supported."""


def select(unit):
    def is_serialize(node):
        return (node.tag == 'static_call' and node.get('namespace') == 'fn'
                and node.get('builtin') == 'serialize' and len(node) == 2)

    calls = [function for function in unit.findall('function')
             if any(is_serialize(n) for n in function.iter('static_call'))]
    if not calls:
        return
    constants = {c.get('id'): c for c in unit.findall('constant')}

    def string(items):
        if len(items) == 1 and items[0].tag == 'string':
            return bytes.fromhex(items[0].get('hex')).decode()
        return None

    def resolve(node, slots):
        if node.tag == 'slot':
            return slots.get(node.get('id'))
        if node.tag == 'sequence' and not len(node):
            return {}
        if node.tag == 'const':
            items = constants[node.get('id')]
            if not len(items):
                return {}
            if len(items) == 1 and items[0].tag == 'map':
                return {string(pair[0]): string(pair[1]) for pair in items[0]}
            return string(items)
        if node.tag == 'coerce' and node.get('type') == 'item':
            return resolve(node[0], slots)
        if node.tag == 'map_constructor' and len(node) % 2 == 0:
            options = {}
            for key, value in zip(node[::2], node[1::2]):
                name = resolve(key, slots)
                if not isinstance(name, str):
                    return None
                options[name] = resolve(value, slots)
            return options
        return None

    for function in calls:
        slots = {}
        # Checked IR uses nested let nodes for sequential evaluation. Traverse
        # iteratively so a long application does not exhaust the Python stack.
        pending = [('visit', function, None)]
        while pending:
            action, node, previous = pending.pop()
            if action == 'restore':
                slots[node.get('slot')] = previous
            elif action == 'bind':
                slot = node.get('slot')
                pending.append(('restore', node, slots.get(slot)))
                slots[slot] = resolve(node[0], slots)
                pending.append(('visit', node[1], None))
            elif node.tag == 'let':
                pending.append(('bind', node, None))
                pending.append(('visit', node[0], None))
            else:
                if is_serialize(node):
                    options = resolve(node[1], slots)
                    if isinstance(options, dict):
                        method = options.get('method', 'xml')
                        if method in ('xml', 'text') and options.keys() <= {'method', 'item-separator'}:
                            node.set('namespace', 'serialization-internal')
                            node.set('builtin', 'serialize-profile')
                        elif (method == 'json' and options.keys() <= {
                                'method', 'escape-solidus', 'allow-duplicate-names', 'json-lines', 'indent'}):
                            node.set('namespace', 'serialization-internal')
                            node.set('builtin', 'serialize-json')
                pending.extend(('visit', child, None) for child in reversed(node))
