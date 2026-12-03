"""Recognize checked module shapes and lower the open scanner decision tree."""
import operator
import re
from xml.etree import ElementTree as ET


def literal(node):
    if node.tag == "string_literal":
        # The profile admits literal ASCII spellings. XQuery escapes and entity
        # references need decoding before they can be used as residual bytes.
        text = node.text[1:-1]
        if re.fullmatch(r"[ -~]*", text) and not any(c in text for c in """&"'"""):
            return text
    raise ValueError(f"line {node.get('line')}: expected a plain ASCII string literal")


def match(pattern, node, captures):
    if pattern.tag == "function_call" and pattern[0].text == "p:hole":
        captures[literal(pattern[1][0])] = node
        return True
    if (pattern.tag, pattern.get("flags"), pattern.get("detail"), len(pattern)) != (
        node.tag, node.get("flags"), node.get("detail"), len(node)):
        return False
    if not len(node):
        if node.tag == "string_literal":
            return literal(pattern) == literal(node)
        return pattern.text == node.text
    return all(a.get("field") == b.get("field") and match(a, b, captures)
               for a, b in zip(pattern, node))


def tree(kind, *children, **attrs):
    result = ET.Element(kind, attrs)
    result.extend(children)
    return result


CODES = ("unknown-option", "missing-jobs", "jobs-syntax", "jobs-range")


def error_code(node):
    code = literal(node)
    if code not in CODES:
        raise ValueError(f"line {node.get('line')}: diagnostic outside the WIT enum")
    return code


def lower(module, profile, rules, config):
    holes = {}
    if not match(profile, module, holes):
        raise ValueError("module declarations, helper bodies or scan loop outside word-scanner profile")
    patterns = {fn[0].text.split(':')[1]: fn.find('enclosed_expression')[0]
                for fn in rules.findall('.//function_declaration')}

    def rule(name, node):
        captures = {}
        return captures if match(patterns[name], node, captures) else None

    def bytestring(node):
        return bytes(int(b.text) for b in node.findall('byte'))

    end = bytestring(config.find('end/literal'))
    opt = bytestring(config.find('option/literal'))
    prefix = bytestring(config.find('prefix/literal'))
    flags = [bytestring(n) for n in config.findall('flags/literal')]

    def word(node):
        if node.tag == 'variable_reference' and node[0].text == 'w':
            return tree('word')
        if node.tag == 'variable_reference' and node[0].text in ('opt', 'prefix'):
            value = opt if node[0].text == 'opt' else prefix
        elif rule('endword', node) is not None:
            value = end
        else:
            value = literal(node).encode('ascii')
        return tree('bytes', hex=value.hex())

    def predicate(node):
        if node.tag == 'parenthesized_expression' and len(node) == 1:
            return predicate(node[0])
        if node.tag in ('and_expression', 'or_expression'):
            return tree(node.tag.split('_')[0], predicate(node[0]), predicate(node[1]))
        if node.tag == 'comparison_expression':
            op = node.get('op')
            if op == 'general_equal' and rule('flags', node[1]) is not None:
                return tree('any', *(tree('equal', word(node[0]), tree('bytes', hex=f.hex())) for f in flags))
            if op in ('value_equal', 'value_not_equal', 'general_equal'):
                return tree('different' if op == 'value_not_equal' else 'equal', word(node[0]), word(node[1]))
        if node.tag == 'function_call' and node[0].text == 'starts-with' and len(node[1]) == 2:
            return tree('starts', *(word(arg) for arg in node[1]))
        raise ValueError(f"line {node.get('line')}: unsupported word predicate {node.tag}")

    def action(node):
        read = rule('read', node)
        if read is not None:
            return tree('read', missing=error_code(read['missing']))
        if node.tag == 'if_expression':
            return tree('choose', predicate(node[0]), action(node[1]), action(node[2]))
        if rule('rest', node) is not None:
            return tree('rest')
        next_word = rule('advance', node)
        if next_word is not None:
            event, stride = next_word['event'], next_word['stride']
            if stride.tag != 'integer_literal' or not 1 <= int(stride.text) <= 4294967295:
                raise ValueError(f"line {stride.get('line')}: expected a positive u32 tail increment")
            for name in ('file', 'verbose'):
                if rule(name, event) is not None:
                    return tree('advance', event=name, stride=str(int(stride.text)))
        reject = rule('reject', node)
        if reject is not None:
            offset = reject['offset']
            if offset.tag == 'integer_literal' and 0 <= int(offset.text) <= 4294967295:
                return tree('reject', code=error_code(reject['code']), offset=str(int(offset.text)))
        raise ValueError(f"line {node.get('line')}: unsupported scanner action {node.tag}")

    number = config.find('number')
    width = int(number.find('decimal').get('max-digits'))
    limit = 10 ** width
    # Comparisons of n to constants are constant between adjacent cut points.
    # This proves the successful result fits the output schema over the ENTIRE
    # language of the grammar, including values excluded by interior holes.
    cuts = {0, limit}
    operations = {'value_less': operator.lt, 'value_greater': operator.gt,
                  'value_less_or_equal': operator.le, 'value_greater_or_equal': operator.ge,
                  'value_equal': operator.eq, 'value_not_equal': operator.ne}

    def range_test(n):
        if n.tag == 'parenthesized_expression' and len(n) == 1:
            return range_test(n[0])
        if n.tag in ('and_expression', 'or_expression'):
            left, right = map(range_test, n)
            if n.tag == 'and_expression':
                return lambda v: left(v) and right(v)
            return lambda v: left(v) or right(v)
        if (n.tag == 'comparison_expression' and n.get('op') in operations and
                n[0].tag == 'variable_reference' and n[0][0].text == 'n'):
            rhs = n[1]
            if rule('min', rhs) is not None:
                bound = int(number.get('min'))
            elif rule('max', rhs) is not None:
                bound = int(number.get('max'))
            elif rhs.tag == 'integer_literal':
                bound = int(rhs.text)
            else:
                raise ValueError(f"line {rhs.get('line')}: unsupported numeric bound")
            cuts.update(k for k in (bound, bound + 1) if 0 < k < limit)
            compare = operations[n.get('op')]
            return lambda v: compare(v, bound)
        raise ValueError(f"line {n.get('line')}: unsupported jobs range predicate")

    rejects = range_test(holes['range-test'])
    ranges = []
    points = sorted(cuts)
    for start, stop in zip(points, points[1:]):
        if rejects(start):
            continue
        if start < 1 or stop > 65:
            raise ValueError("jobs predicate admits a value outside the output schema's 1..64")
        if ranges and ranges[-1][1] == start:
            ranges[-1][1] = stop
        else:
            ranges.append([start, stop])
    accepted = tree('numbers', *(tree('interval', low=str(a), high=str(b-1)) for a,b in ranges))
    return tree('scanner', action(holes['dispatch']), accepted, option=opt.hex(), prefix=prefix.hex(),
                width=str(width), default=config.get('default'), update=config.get('jobs-update'),
                syntax=error_code(holes['syntax-code']), range=error_code(holes['range-code']))
