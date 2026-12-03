"""Bind regex record methods to the checked pattern and flags at compilation."""
from .ir import op
from .regex_automata import graph_for
from .semantic import CLOSURE, MAP, value
from .static_strings import known, string


def compile_record(c, b, operands):
    def lexical(operand):
        items = known(c, operand)
        if items is not None and len(items) == 1 and items[0].tag == 'string':
            return bytes.fromhex(items[0].get('hex')).decode()
        if items is not None and not len(items):
            return ()
        return None

    pattern = lexical(operands[0])
    flags = lexical(operands[1]) if len(operands) == 2 else ''
    if pattern == ():
        return b.bind(op('fail', c.error_number('XPTY0004')))
    if flags == ():
        flags = ''
    if pattern is None or flags is None:
        return None
    graph = graph_for(pattern, flags)
    if graph is None:
        return None
    if 'error' in graph:
        return b.bind(op('fail', c.error_number(graph['error'])))

    schema = c.unit.find("record-type[@uri='http://www.w3.org/2005/xpath-functions'][@name='compiled-regex-record']")
    fields = []
    for field in schema:
        name = bytes.fromhex(field.get('hex')).decode()
        if name in ('pattern', 'flags'):
            seq = string(c, pattern if name == 'pattern' else flags)
        else:
            signature = field.get('type')
            arity = len(c.unit.find(f"signature[@id='{signature}']").findall('parameter'))
            key = ('regex-method', name, arity, (pattern, flags))
            target = c.native_refs.setdefault(key, len(c.fns) + 1 + len(c.native_refs))
            c.native_types[key] = signature
            seq = value(b, CLOSURE, c.struct([target]))
        fields.append(b.record([c.string_key(name), seq]))
    return c.invoke(b, c.standard['regex-internal', 'compiled', 1], [value(b, MAP, b.vector(fields))])


def method(c, b, name, args, context):
    from .regex_ops import specialize
    pattern, flags = context
    return specialize(c, b, name, [args[0], string(c, pattern), *args[1:], string(c, flags)])
