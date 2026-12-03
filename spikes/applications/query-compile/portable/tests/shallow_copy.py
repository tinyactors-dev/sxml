"""Compare XSLT 4.0 copies across node kinds with SXML's transformation engine."""
from pathlib import Path
import tempfile
from check import reference, targets
from checked import compile_all

sheet='''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:array="http://www.w3.org/2005/xpath-functions/array" xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:err="http://www.w3.org/2005/xqt-errors">
  <xsl:param name="s" as="xs:string" required="yes"/>
  <xsl:template match="/">
    <xsl:variable name="doc" select="parse-xml('&lt;p:r xmlns:p=&quot;u&quot; a=&quot;keep&quot;&gt;body&lt;!--c--&gt;&lt;?p pi?&gt;&lt;/p:r&gt;')"/>
    <xsl:variable name="copies" as="item()*">
      <xsl:for-each select="($doc, $doc/*, $doc/*/@*, $doc/*/node(), $s)">
        <xsl:copy><xsl:sequence select="if (. instance of element() or . instance of document-node()) then $s else error()"/></xsl:copy>
      </xsl:for-each>
    </xsl:variable>
    <xsl:variable name="j" select="jtree({'a':[(1,2),3]})"/>
    <xsl:variable name="m" as="item()"><xsl:copy select="$j">
      <xsl:sequence select="({'k':1},{'k':$s})"/>
    </xsl:copy></xsl:variable>
    <xsl:variable name="a" as="item()"><xsl:copy select="$j/a">
      <xsl:sequence select="($j/a/1, $s)"/>
    </xsl:copy></xsl:variable>
    <xsl:variable name="leaf" as="item()"><xsl:copy select="$j/a/1">
      <xsl:sequence select="error()"/>
    </xsl:copy></xsl:variable>
    <xsl:sequence select="($copies ! string(.),name($copies[2]),count($copies[2]/@*),
      $copies[2]/namespace::*[name()='p'] ! string(.),
      $copies[1] is $doc, $copies[3] is $doc/*/@*, name($copies[6]),
      $m is $j, $m?k,jkey($a),empty($a/..),array:size(jvalue($a)),
      $a?1, $a?2, jkey($leaf),jvalue($leaf),empty($leaf/..)) ! string(.)"/>
    <xsl:try><xsl:copy select="$j"><xsl:sequence select="17"/></xsl:copy>
      <xsl:catch errors="err:XTTE3375"><xsl:sequence select="'invalid map content'"/></xsl:catch>
    </xsl:try>
  </xsl:template>
</xsl:stylesheet>'''

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run">'
        '<function name="run" params="string" result="seq:string"/>'
        '</interface><stylesheet source="copy.xsl"/></application>')
    (app/'copy.xsl').write_text(sheet)
    compile_all(app,app/'out')
    inputs=['','a b','猫']
    expected=[reference(app,[item],app) for item in inputs]
    got=targets(app/'out',inputs)
    assert got==expected,(got,expected)
    print('XSLT copies of documents, elements, attributes, text, comments, PIs, atomic values and JNodes agree on all three targets')
