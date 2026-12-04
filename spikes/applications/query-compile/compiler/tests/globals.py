"""Compare global initialization, identity and error paths on three targets."""
import json
from pathlib import Path
import sys
import tempfile
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

DECLARATIONS = """declare variable $i as xs:integer external;
declare variable $never := error();
declare variable $saved := element saved { $i };
declare variable $alias := $saved;
declare variable $recovered := try {error()} catch err:FOER0000 {$alias};
declare variable $bad := if ($i mod 2 = 0) then error() else $saved;"""
BODY = """let $caught := try {
    if (string($saved) ne 'unused') then error() else 'unexpected'
  } catch err:FOER0000 { 'caught' },
  $scratch := element scratch {for $n in 1 to 25 return element item {$n}},
  $first := if ($i mod 2 = 0) then 'unused' else string($bad),
  $second := string($recovered is $saved)
return ($caught,string(count($scratch/*)),string($saved),string($saved is $alias),$first,$second)"""

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app / 'main.xq').write_text(DECLARATIONS + BODY)
    (app / 'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="u32" result="seq:string"/></interface><query source="main.xq"/></application>')
    make(app, app / 'out')
    inputs = [0, 1, 2, 19]
    expected = []
    for value in inputs:
        prolog = DECLARATIONS.replace('external', ':= ' + str(value))
        query = prolog + 'serialize(array{' + BODY + '},map{"method":"json"})'
        expected.append(json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query])))
    assert targets(app / 'out', inputs) == expected
    error_body = "try {string($bad)} catch err:FOER0000 {'surrounding handler'}"
    (app / 'main.xq').write_text(DECLARATIONS + error_body)
    make(app, app / 'out')
    result = execute(['node', ROOT / 'portable/tests/targets.mjs', app / 'out', '--expect-error=111'],
                     input=json.dumps([0,2]).encode())
    assert json.loads(result) == [111,111]
    assert targets(app / 'out', [1,19]) == [['1'],['19']]
    print('lazy globals, identity, error boundaries and cached nodes across an arena rewind', flush=True)

    sheet = app / 'rules.xsl'
    sheet.write_text('''<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
      <xsl:mode on-no-match="deep-skip"/>
      <xsl:variable name="page" select="/*"/>
      <xsl:variable name="copy"><held/></xsl:variable>
      <xsl:variable name="alias" select="$copy"/>
      <xsl:template match="/"><xsl:apply-templates select="/*"/></xsl:template>
      <xsl:template match="r"><xsl:sequence select="string($page is .),string($copy is $alias),name($page),string($page)"/>
        <xsl:apply-templates select="x"/></xsl:template>
      <xsl:template match="x"><xsl:sequence select="string($page is parent::*),string($copy is $alias)"/></xsl:template>
      </xsl:stylesheet>''')
    manifest = ET.parse(ROOT / 'portable/tree.xml')
    manifest.getroot().remove(manifest.find('query'))
    ET.SubElement(manifest.getroot(), 'stylesheet', source='rules.xsl', input='source')
    manifest.write(app / 'app.xml')
    make(app, app / 'out')
    # The global context document and a mode's initial source share identity.
    rows = [
        dict(kind=0, parent=0, last=4, name='', uri='', value='tree'),
        dict(kind=1, parent=1, last=4, name='r', uri='', value='tree'),
        dict(kind=1, parent=2, last=4, name='x', uri='', value='tree'),
        dict(kind=3, parent=3, last=4, name='', uri='', value='tree'),
    ]
    query = ('serialize(array{transform(map{"stylesheet-node":doc("' + sheet.as_uri() +
             '"),"source-node":parse-xml("<r><x>tree</x></r>"),"delivery-format":"raw"})?output},map{"method":"json"})')
    expected = json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query]))
    assert targets(app / 'out', [rows]) == [expected], expected
    print('stylesheet globals share the initial source across recursive template dispatch', flush=True)
