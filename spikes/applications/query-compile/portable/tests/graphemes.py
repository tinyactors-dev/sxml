"""Run every QT4 grapheme test as live data through one compiled application."""
from pathlib import Path
import re
import tempfile
from xml.etree import ElementTree as E
from check import COMPILER, make, targets

# The fixtures contain only quoted literals and integer codepoint lists. Read
# their scalars directly, including controls the XML 1.0 query harness skips.
literal = re.compile(r'"(?:[^"]|"")*"|codepoints-to-string\(\s*(?:\([\d,\s]+\)|\d+)\s*\)')


def strings(expression):
    if expression == '()': return []
    if expression == "''": return ['']
    values = []
    while expression:
        m = literal.match(expression)
        if m is None: raise ValueError(expression)
        token = m.group()
        values.append(token[1:-1].replace('""','"') if token.startswith('"')
                      else ''.join(chr(int(n)) for n in re.findall(r'\d+', token)))
        expression = expression[m.end():].strip()
        if expression:
            if not expression.startswith(','): raise ValueError(expression)
            expression = expression[1:].strip()
    return values


with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="array:string" result="seq:string"/></interface><query source="q.xq"/></application>')
    (app/'q.xq').write_text('declare variable $s external; graphemes($s?*)')
    make(app, app/'out', 'checked')
    cases = E.parse(COMPILER.parents[2]/'third_party/qt4tests/fn/graphemes.xml').findall('{*}test-case')
    for start in range(0, len(cases), 64):
        batch = cases[start:start+64]
        inputs = []
        for case in batch:
            test = case.findtext('{*}test').strip()
            assert test.startswith('graphemes(') and test.endswith(')')
            inputs.append(strings(test[10:-1]))
        actual = targets(app/'out', inputs)
        for case, result in zip(batch, actual, strict=True):
            allowed = [strings(a.text.strip()) for a in case.findall('.//{*}assert-deep-eq')]
            if case.find('.//{*}assert-empty') is not None: allowed.append([])
            assert result in allowed, (case.get('name'), result, allowed)
    print(f'{len(cases)} runtime grapheme cases agreed with W3C expectations on native C, standalone JS and Wasm')
