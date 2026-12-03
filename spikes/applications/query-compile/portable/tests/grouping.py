"""Run XSLT's six grouping methods over populations supplied to the compiled artifacts."""
from pathlib import Path
import tempfile

from check import make, reference, targets

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="test.xsl"/></application>')
    methods = [
        ('group-by="(., substring(.,1,1), .)"', 'by'),
        ('group-by="if (. eq \'-\') then () else (.,string-length(.))" composite="yes"', 'composite'),
        ('group-adjacent="."','adjacent'),
        ('group-adjacent="if (. eq \'-\') then () else (.,string-length(.))" composite="yes"', 'adjacent-composite'),
        ('group-starting-with=".[. eq \'a\']"', 'start'),
        ('group-ending-with=".[. eq \'a\']"', 'end'),
    ]
    groups = ''.join(f'''<xsl:for-each-group select="$words" {attributes}>
        <xsl:variable name="key" as="xs:string">
          <xsl:try><xsl:sequence select="string-join(current-grouping-key()!string(.),',')"/>
            <xsl:catch><xsl:sequence select="local-name-from-QName($err:code)"/></xsl:catch></xsl:try>
        </xsl:variable>
        <xsl:sequence select="'{name}|' || position() || '/' || last() || ':' ||
            $key || ':' || string-join(current-group(),' ')"/>
        </xsl:for-each-group>''' for attributes,name in methods)
    (app/'test.xsl').write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
        xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:err="http://www.w3.org/2005/xqt-errors"
        default-collation="http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive">
        <xsl:param name="text" as="xs:string"/>
        <xsl:template match="/"><xsl:variable name="words" select="tokenize($text)"/>'''+groups+'''
        <xsl:try><xsl:for-each-group select="$words" group-adjacent="if (. eq '-') then () else .">
          <xsl:sequence select="'valid:' || string-join(current-group())"/>
        </xsl:for-each-group><xsl:catch><xsl:sequence select="local-name-from-QName($err:code)"/></xsl:catch></xsl:try>
        </xsl:template></xsl:stylesheet>''')
    inputs = ['', 'a', 'A a aa A - - Aa b bb a', 'b A b a', '- x -', '猫 猫 A 猫 a']
    expected = [reference(app,[text],app) for text in inputs]
    make(app, app/'out', 'checked')
    actual = targets(app/'out',inputs)
    assert actual == expected, [(text,a,b) for text,a,b in zip(inputs,actual,expected) if a!=b]
    assert 'XTTE1100' in expected[2]
    print('All six grouping methods matched SXML on three targets for six runtime populations')
