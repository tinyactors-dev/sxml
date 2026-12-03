"""Exercise stylesheet accumulator rules against trees built from a runtime input."""
from pathlib import Path
from tempfile import TemporaryDirectory
from check import make, reference, targets

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="main.xsl"/></application>')
    (app/'main.xsl').write_text('''<xsl:stylesheet version="4.0"
        xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema"
        xmlns:err="http://www.w3.org/2005/xqt-errors" xmlns:k="urn:accumulator">
      <xsl:param name="s" as="xs:string"/>
      <xsl:mode use-accumulators="k:sum"/>
      <xsl:accumulator name="k:sum" as="xs:integer" initial-value="0">
        <xsl:accumulator-rule match="v" select="$value + xs:integer(@n)"/>
        <xsl:accumulator-rule match="v" phase="end" select="$value + 1"/>
      </xsl:accumulator>
      <xsl:accumulator name="off" initial-value="10"><xsl:accumulator-rule match="v" select="$value"/></xsl:accumulator>
      <xsl:template match="/">
        <xsl:variable name="one"><r><xsl:for-each select="tokenize($s)"><v n="{.}"/></xsl:for-each></r></xsl:variable>
        <xsl:variable name="two"><r><v n="7"/></r></xsl:variable>
        <xsl:for-each select="($one,$two,$one)//v">
          <xsl:sequence select="accumulator-before('k:sum')||'/'||accumulator-after('Q{urn:accumulator}sum')"/>
          <xsl:variable name="saved" as="element()"><xsl:copy-of select="." copy-accumulators="yes"/></xsl:variable>
          <xsl:for-each select="$saved"><xsl:sequence select="string(accumulator-after('k:sum'))"/></xsl:for-each>
        </xsl:for-each>
        <xsl:try><xsl:sequence select="string(accumulator-before('off'))"/>
          <xsl:catch><xsl:sequence select="local-name-from-QName($err:code)"/></xsl:catch></xsl:try>
      </xsl:template></xsl:stylesheet>''')
    inputs = ['', '1', '2 3', '-6 12 34']
    expected = [reference(app,[s],app) for s in inputs]
    assert expected[2] == ['2/3','3','6/7','7','7/8','8','XTDE3362'], expected
    make(app, app/'out', 'checked')
    actual = targets(app/'out', inputs)
    assert actual == expected, [(s,a,e) for s,a,e in zip(inputs,actual,expected) if a!=e]
    print('Grounded accumulator rule phases, document scope and copy correspondence matched SXML across C, JS and Wasm')
