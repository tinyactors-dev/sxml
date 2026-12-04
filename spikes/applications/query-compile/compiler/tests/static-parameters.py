"""Static parameters, dynamic defaults and diagnostics through the public command."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import make, run, targets

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app / 'main.xsl').write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
      xmlns:xs="http://www.w3.org/2001/XMLSchema">
      <xsl:param name="value" static="yes" as="xs:float" select="2.5e0 cast as xs:float"/>
      <xsl:param name="pi" as="xs:double" select="3.25e0"/>
      <xsl:template name="start"><xsl:sequence select="$value instance of xs:float, $value lt $pi, $value eq 2.5e0"/></xsl:template>
      </xsl:stylesheet>''')
    doc = ET.fromstring('<application><interface entry="run"><function name="run" params="u32" result="seq:bool"/></interface>'
                        '<stylesheet source="main.xsl" initial-template="start" input="none"/></application>')
    write = lambda: ET.ElementTree(doc).write(app / 'app.xml')
    sheet = doc.find('stylesheet')
    write()
    make(app, app / 'out')
    assert targets(app / 'out', [0]) == [[True, True, True]]
    param = ET.SubElement(sheet, 'static-param', {'name': 'value', 'as': 'xs:float', 'value': '4'})
    write()
    make(app, app / 'out')
    assert targets(app / 'out', [0]) == [[True, False, False]]

    def reject(message):
        write()
        cmd = run([str(ROOT / 'compile'), str(app), '--target', 'js', '--out', str(app / 'bad')], capture_output=True)
        assert cmd.returncode and message in cmd.stderr.decode(), cmd.stderr

    duplicate = ET.SubElement(sheet, 'static-param', {'name': 'Q{}value', 'value': 'shadow'})
    reject('Duplicate expanded static parameter')
    sheet.remove(duplicate)
    param.set('name', 'p:value')
    reject('Expected an unprefixed or URI-qualified name')
    param.set('name', 'value')
    param.set('as', 'xs:string) or (true')
    reject('Unknown XML Schema atomic constructor')
    print('Static float override, independent dynamic default, duplicate expanded names and malformed metadata checked')
