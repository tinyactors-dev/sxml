"""Resolve dynamic lexical names at the expression that owns the namespace bindings."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'portable/tests'))
from check import SXML, execute, make, targets

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    sheet = app / 'sheet.xsl'
    sheet.write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
        xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:p="urn:outer">
      <xsl:param name="n" as="xs:integer" required="yes"/>
      <xsl:template match="/">
        <xsl:variable name="lex" select="concat('p:k',$n)"/>
        <xsl:sequence select="expanded-QName(xs:QName($lex))"/>
        <xsl:sequence xmlns:p="urn:inner" select="expanded-QName(xs:QName($lex))"/>
        <xsl:sequence xmlns:p="urn:third" select="expanded-QName(parse-QName($lex))"/>
      </xsl:template>
    </xsl:stylesheet>''')
    (app / 'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="u32" result="seq:string"/></interface><stylesheet source="sheet.xsl"/></application>')
    make(app, app/'out')
    inputs = [0, 37]
    expected = []
    for n in inputs:
        query = ('serialize(array{transform(map{"stylesheet-node":doc("' + sheet.as_uri() +
                 '"),"source-node":document{<root/>},"delivery-format":"raw",'
                 '"stylesheet-params":map{QName("","n"):' + str(n) + '}})?output},map{"method":"json"})')
        expected.append(json.loads(execute([SXML, 'xquery', '--method=text', '--expression=' + query])))
    assert expected == [[f'Q{{urn:{ns}}}k{n}' for ns in ('outer','inner','third')] for n in inputs], expected
    actual = targets(app/'out', inputs)
    assert actual == expected, (actual, expected)
    print('Three expression-local namespace bindings agreed with native XSLT on all targets')
