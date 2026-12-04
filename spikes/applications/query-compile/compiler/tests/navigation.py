"""Compare a runtime document tape to the same document parsed directly by SXML."""
import json
from pathlib import Path
import sys
import tempfile
from xml.dom import Node, minidom
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
COMPILER = HERE.parents[1]
sys.path.insert(0, str(COMPILER / 'portable/tests'))
from check import SXML, execute, make, targets
from documents import tape as element_tape

DOCUMENTS = [
    '<r/>',
    '<r>te<!--ignored-->xt</r>',
    '<r>A<!--note--><?p message?><x id="1">B<x id="2"/>C</x><y/><x/>D</r>',
    '<r xmlns:p="urn:example"><p:x>π</p:x><x p:id="a"/><p:z><x>😀</x></p:z></r>',
]
KINDS = {Node.DOCUMENT_NODE: 0, Node.ELEMENT_NODE: 1, Node.ATTRIBUTE_NODE: 2,
         Node.TEXT_NODE: 3, Node.COMMENT_NODE: 4, Node.PROCESSING_INSTRUCTION_NODE: 5}


def tape(text):
    rows = []

    def visit(node, parent):
        ordinal = len(rows) + 1
        kind = KINDS[node.nodeType]
        row = dict(kind=kind, parent=parent, name=node.localName or (node.target if kind == 5 else ''),
                   uri=node.namespaceURI or '', value=node.nodeValue or '')
        rows.append(row)
        if node.attributes:
            for attr in node.attributes.values():
                if attr.namespaceURI != 'http://www.w3.org/2000/xmlns/':
                    visit(attr, ordinal)
        if kind in (0, 1):
            for child in node.childNodes:
                visit(child, ordinal)
            row['value'] = ''.join(r['value'] for r in rows[ordinal:] if r['kind'] == 3)
        row['last'] = len(rows)

    visit(minidom.parseString(text), 0)
    return rows


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    manifest = ET.parse(COMPILER / 'portable/tree.xml')
    manifest.find('query').set('source', 'main.xq')
    manifest.write(work / 'app.xml')
    ns = 'declare namespace p="urn:example";'
    for case in ET.parse(HERE / 'navigation.xml').getroot():
        body = case.text.strip()
        (work / 'main.xq').write_text(ns + 'declare variable $d as document-node() external;' + body)
        make(work, work / 'out')
        expected = []
        oracle = case.get('oracle', body)
        for doc in DOCUMENTS:
            query = ns + "let $d:=parse-xml('" + doc + "') return serialize(array{" + oracle + '},map{"method":"json"})'
            expected.append(json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query])))
        actual = targets(work / 'out', [tape(doc) for doc in DOCUMENTS])
        assert actual == expected, (case.get('name'), actual, expected)
        print(case.get('name'), flush=True)

    manifest.getroot().remove(manifest.find('query'))
    sheet = HERE / 'navigation.xsl'
    entry = ET.SubElement(manifest.getroot(), 'stylesheet', source=str(sheet))
    expected = []
    for doc in DOCUMENTS:
        query = ('serialize(array{transform(map{"stylesheet-node":doc("' + sheet.as_uri() +
                 '"),"source-node":parse-xml(\'' + doc + '\'),"delivery-format":"raw"})?output},map{"method":"json"})')
        expected.append(json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query])))
    for binding in ('source', 'auto'):
        entry.set('input', binding)
        manifest.write(work / 'app.xml')
        make(work, work / 'out')
        assert targets(work / 'out', [tape(doc) for doc in DOCUMENTS]) == expected
        print('principal stylesheet source (' + binding + ')', flush=True)

    invalid = [[]]
    for index, fields in [(0, {'kind': 1}), (1, {'parent': 2}), (1, {'last': 65535}),
                          (2, {'kind': 8}), (3, {'parent': 2}), (3, {'last': 5})]:
        rows = tape('<r><a>t</a><b/>u</r>')
        rows[index].update(fields)
        invalid.append(rows)
    status = execute(['node', COMPILER / 'portable/tests/targets.mjs', work / 'out', '--expect-error=100'],
                     input=json.dumps(invalid).encode())
    assert json.loads(status) == [100] * len(invalid)
    print('invalid root, parent, subtree boundary, and node kind rejected on all targets', flush=True)

    manifest.getroot().remove(entry)
    interface = manifest.find('interface')
    record = ET.SubElement(interface, 'record', name='Pair')
    for name in ('left', 'right'):
        ET.SubElement(record, 'field', name=name, type='array:Node')
    interface.find('function').set('params', 'Pair')
    interface.find('function').set('result', 'seq:bool')
    ET.SubElement(manifest.getroot(), 'query', source='main.xq')
    manifest.write(work / 'app.xml')
    (work / 'main.xq').write_text('declare variable $left as document-node() external;'
        'declare variable $right as document-node() external;'
        '($left is root($left), $left is $right, count(($left,$left,$right)/r) eq 2,'
        'count($left | $left/r | $left) eq 2, deep-equal($left/r ! string(.),$right/r ! string(.)))')
    make(work, work / 'out')
    assert targets(work / 'out', [dict(left=tape(doc), right=tape(doc)) for doc in DOCUMENTS]) == [
        [True, False, True, True, True] for doc in DOCUMENTS]
    print('distinct documents retained separate identity for equal source data', flush=True)

    interface.remove(record)
    interface.find('function').set('params', 'array:Node')
    interface.find('function').set('result', 'seq:string')
    manifest.getroot().remove(manifest.find('query'))
    for sheet, docs, modes in [
        (COMPILER / 'examples/checked/modes/rules.xsl',
         ['<article/>', '<article><cite ref="  Two  words "/><cite/><other/></article>'], ['']),
        (HERE / 'navigation-modes.xsl', DOCUMENTS, ['', 'Q{urn:tree-modes}inspect']),
        (HERE / 'simple-content.xsl', ['<r/>','<r><a>A</a></r>','<r><a>é</a><b>😀</b><c>AB</c></r>'], [''])
    ]:
        entry = ET.SubElement(manifest.getroot(), 'stylesheet', source=str(sheet))
        for mode in modes:
            if mode:
                entry.set('initial-mode', mode)
            manifest.write(work / 'app.xml')
            make(work, work / 'out')
            expected = []
            for doc in docs:
                opts = ',"initial-mode":QName("urn:tree-modes","inspect")' if mode else ''
                query = ('serialize(array{transform(map{"stylesheet-node":doc("' + sheet.as_uri() +
                         '"),"source-node":parse-xml(\'' + doc + '\'),"delivery-format":"raw"' + opts + '})?output},map{"method":"json"})')
                expected.append(json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query])))
            assert targets(work / 'out', [tape(doc) for doc in docs]) == expected, (sheet, mode, expected)
            print('template rules in ' + sheet.name + ' (' + (mode or 'default') + ')', flush=True)
        manifest.getroot().remove(entry)

    original = COMPILER / 'examples/checked/modes'
    make(original, work / 'original-modes')
    compact = [[], element_tape('<article><cite ref="  green  leaf "/><cite/><cite ref=""/></article>')]
    assert targets(work / 'original-modes', compact) == [[], ['green leaf', 'missing', '']]
    print('original mode application compiled with its element/attribute interface', flush=True)

    # The observer returns a boolean, while the imported mode returns strings.
    # Move the stylesheets into a fresh module hierarchy to exercise URI closure.
    modules = work / 'module files'
    modules.mkdir()
    (modules / 'rules.xsl').write_text('''<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
      <xsl:mode on-no-match="deep-skip"/><xsl:template match="x"><xsl:sequence select="string(@id)"/></xsl:template>
      </xsl:stylesheet>''')
    (modules / 'support.xsl').write_text('''<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
      <xsl:include href="rules.xsl"/></xsl:stylesheet>''')
    sheet = work / 'observe.xsl'
    sheet.write_text('''<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
       xmlns:p="urn:observe" xmlns:xs="http://www.w3.org/2001/XMLSchema">
       <xsl:import href="module%20files/support.xsl"/>
       <xsl:template name="p:observe"><xsl:variable name="items" as="xs:string*">
         <xsl:apply-templates select="r//x"/></xsl:variable>
         <xsl:sequence select="exists($items)"/></xsl:template>
       <xsl:template name="p:constant"><xsl:sequence select="true()"/></xsl:template>
       </xsl:stylesheet>''')
    # SXML's file resolver needs a path without percent escapes. The oracle
    # loads the identical modules through a second name in the test directory.
    (work / 'modules').symlink_to(modules, target_is_directory=True)
    oracle_sheet = work / 'oracle.xsl'
    oracle_sheet.write_text(sheet.read_text().replace('module%20files/', 'modules/'))
    entry = ET.SubElement(manifest.getroot(), 'stylesheet', source=str(sheet))
    interface.find('function').set('result', 'bool')
    fields = interface.find("record[@name='Node']")
    for field in ('prefix', 'baseUri', 'idFlags'):
        ET.SubElement(fields, 'field', name=field, type='u32' if field == 'idFlags' else 'string')
    for binding, initial in [('source', 'observe'), ('none', 'constant')]:
        interface.find('function').set('params', 'array:Node' if binding == 'source' else 'u32')
        entry.set('initial-template', 'Q{urn:observe}' + initial)
        entry.set('input', binding)
        manifest.write(work / 'app.xml')
        make(work, work / 'out')
        docs = DOCUMENTS if binding == 'source' else [None]
        inputs, expected = [], []
        for doc in docs:
            opts = ',"source-node":parse-xml(\'' + doc + '\')' if doc else ''
            query = ('transform(map{"stylesheet-node":doc("' + oracle_sheet.as_uri() + '"),"delivery-format":"raw",'
                     '"initial-template":QName("urn:observe","' + initial + '")' + opts + '})?output')
            expected.append(execute([SXML, 'xquery', '--method=text', '--expression=' + query]).strip() == b'true')
            inputs.append([dict(row, prefix='', baseUri='', idFlags=0) for row in tape(doc)] if doc else 0)
        assert targets(work / 'out', inputs) == expected
        print('imported named template with ' + binding + ' binding', flush=True)
