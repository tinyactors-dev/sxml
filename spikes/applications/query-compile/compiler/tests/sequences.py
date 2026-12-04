"""Compare the same expression as a main query, a library and an XSLT select."""
import json
from pathlib import Path
import sys
import tempfile
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / 'portable/tests'))
from check import SXML, execute, make, targets

INPUTS = [[], [0], [2], [0, 2, 1, 4], [3, 3, 0, 1], [2, 1, 2, 4, 0]]
XSL = 'http://www.w3.org/1999/XSL/Transform'
XS = 'http://www.w3.org/2001/XMLSchema'


def compile_source(directory, kind, result, body):
    app = ET.Element('application')
    interface = ET.SubElement(app, 'interface', entry='run')
    ET.SubElement(interface, 'function', name='run', params='seq:u32', result=result)
    if kind == 'stylesheet':
        src = 'sheet.xsl'
        root = ET.Element(f'{{{XSL}}}stylesheet', version='3.0', attrib={
            'xmlns:xs': XS, 'xmlns:array': 'http://www.w3.org/2005/xpath-functions/array',
            'xmlns:map': 'http://www.w3.org/2005/xpath-functions/map'})
        ET.SubElement(root, f'{{{XSL}}}param', name='s', required='yes', **{'as': 'xs:integer*'})
        template = ET.SubElement(root, f'{{{XSL}}}template', match='/')
        ET.SubElement(template, f'{{{XSL}}}sequence', select=body)
        ET.ElementTree(root).write(directory / src, encoding='utf-8')
    elif kind == 'library':
        src = 'module.xqm'
        (directory / src).write_text('module namespace t="urn:sequences";\n'
                                    'declare function t:run($s as xs:integer*) {' + body + '};')
    else:
        src = 'main.xq'
        (directory / src).write_text('declare variable $s as xs:integer* external;\n' + body)
    ET.SubElement(app, 'stylesheet' if kind == 'stylesheet' else 'query', source=src)
    ET.ElementTree(app).write(directory / 'app.xml', encoding='utf-8')
    make(directory, directory / 'out')


def reference(directory, kind, body):
    rows = []
    for values in INPUTS:
        bound = '(' + ','.join(map(str, values)) + ')'
        prolog = ''
        if kind == 'stylesheet':
            expr = ('transform(map{"stylesheet-node":doc("' + (directory / 'sheet.xsl').as_uri() +
                    '"),"source-node":document{<root/>},"delivery-format":"raw",'
                    '"stylesheet-params":map{QName("","s"):$s}})?output')
        elif kind == 'library':
            prolog = 'import module namespace t="urn:sequences" at "' + (directory / 'module.xqm').as_uri() + '";'
            expr = 't:run($s)'
        else:
            expr = body
        query = prolog + 'let $s:=' + bound + ' return serialize(array{' + expr + '},map{"method":"json"})'
        rows.append(json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query])))
    return rows


with tempfile.TemporaryDirectory() as tmp:
    count = 0
    for case in ET.parse(HERE / 'sequences.xml').getroot():
        kinds = ('main', 'library') if case.get('language') == 'xquery' else ('main', 'library', 'stylesheet')
        for kind in kinds:
            app = Path(tmp) / case.get('name') / kind
            app.mkdir(parents=True)
            body = case.findtext('body').strip()
            compile_source(app, kind, case.get('result'), body)
            want = reference(app, kind, body)
            got = targets(app / 'out', INPUTS)
            assert got == want, (case.get('name'), kind, got, want)
            count += len(INPUTS)
        print(case.get('name'), flush=True)
    print(f'{count} source/input comparisons against SXML on C, standalone JS and Wasm')

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    sheet = app / 'sheet.xsl'
    sheet.write_text((HERE / 'named-sheet.xsl').read_text())
    (app / 'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="seq:u32" result="seq:u32"/></interface>'
        '<stylesheet source="sheet.xsl" initial-template="Q{urn:demo}start"/></application>')
    make(app, app / 'out')
    expected = []
    for values in INPUTS:
        query = ('let $s:=(' + ','.join(map(str, values)) + ') return serialize(array{transform(map{'
                 '"stylesheet-node":doc("' + sheet.as_uri() + '"),'
                 '"initial-template":QName("urn:demo","start"),"delivery-format":"raw",'
                 '"stylesheet-params":map{QName("","s"):$s}})?output},map{"method":"json"})')
        expected.append(json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query])))
    assert targets(app / 'out', INPUTS) == expected
    print(f'{len(INPUTS)} named-template inputs matched the native SXML transform on all three targets')
