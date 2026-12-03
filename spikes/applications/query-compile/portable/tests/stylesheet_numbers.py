"""Differential tests for place markers computed from application inputs."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import make, reference, targets

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="main.xsl"/></application>')
    (app/'main.xsl').write_text('''<xsl:stylesheet version="4.0"
        xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema"
        xmlns:err="http://www.w3.org/2005/xqt-errors">
      <xsl:param name="s" as="xs:string"/>
      <xsl:template match="/">
        <xsl:variable name="n" select="xs:integer($s)"/>
        <xsl:for-each select="('(01.a)','1','(I)','٠٠١','Ww','[]')">
          <xsl:variable name="value"><xsl:number value="($n,3,4)" format="{.}"/></xsl:variable>
          <xsl:sequence select="string($value)"/>
        </xsl:for-each>
        <xsl:variable name="grouped"><xsl:number value="$n" grouping-size="2" grouping-separator="_" ordinal="yes"/></xsl:variable>
        <xsl:sequence select="string($grouped)"/>
        <xsl:try><xsl:number value="1" grouping-size="{concat($s,'q')}"/>
          <xsl:catch><xsl:sequence select="local-name-from-QName($err:code)"/></xsl:catch></xsl:try>
        <xsl:variable name="tree"><a><a/><a><a/></a></a></xsl:variable>
        <xsl:for-each select="$tree//a">
          <xsl:variable name="pos"><xsl:number level="multiple" count="a" format="(1)"/></xsl:variable>
          <xsl:sequence select="string($pos)"/>
        </xsl:for-each>
      </xsl:template></xsl:stylesheet>''')
    inputs = ['1','22','33','101','12345']
    expected = [reference(app,[s],app) for s in inputs]
    assert expected[-1][6:] == ['1_23_45th','XTDE0030','(1)','(1.1)','(1.2)','(1.2.1)'], expected[-1]
    make(app, app/'out', 'checked')
    actual = targets(app/'out', inputs)
    assert actual == expected, [(s,a,e) for s,a,e in zip(inputs,actual,expected) if a!=e]
    print('Five runtime number inputs matched SXML on C, JS and Wasm across numeric pictures, grouping, errors and document numbering')
