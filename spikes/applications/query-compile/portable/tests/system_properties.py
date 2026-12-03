"""The generated application advertises its own capabilities in both languages."""
from pathlib import Path
from tempfile import TemporaryDirectory
from check import make, targets

manifest = '<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface>{}</application>'
with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text(manifest.format('<stylesheet source="main.xsl"/>'))
    (app/'main.xsl').write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
        xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:x="http://www.w3.org/1999/XSL/Transform"
        xmlns:err="http://www.w3.org/2005/xqt-errors">
      <xsl:param name="s" as="xs:string"/>
      <xsl:variable name="can-evaluate" static="yes" select="system-property('x:supports-dynamic-evaluation') eq 'yes'"/>
      <xsl:template name="branch" use-when="$can-evaluate"><xsl:evaluate xpath="'1 + 1'"/></xsl:template>
      <xsl:template name="branch" use-when="not($can-evaluate)"><xsl:sequence select="'grounded'"/></xsl:template>
      <xsl:template match="/">
        <xsl:try><xsl:sequence select="system-property($s),system-property#1($s)"/>
          <xsl:catch><xsl:sequence select="local-name-from-QName($err:code)"/></xsl:catch></xsl:try>
        <xsl:call-template name="branch"/>
        <xsl:sequence select="string(system-properties()?(QName('http://www.w3.org/1999/XSL/Transform','supports-streaming'))),
          string(system-properties()?#supports-dynamic-xquery),
          string(QName('http://www.w3.org/1999/XSL/Transform','product-name') = available-system-properties())"/>
      </xsl:template></xsl:stylesheet>''')
    make(app, app/'sheet', 'checked')
    names = ['x:product-name','x:supports-streaming','Q{http://www.w3.org/1999/XSL/Transform}supports-dynamic-evaluation',
             'version','undeclared:x','Q{urn:a}p:x','x:unknown']
    common = ['grounded','false','false','true']
    expected = [[v,v,*common] if v!='XTDE1390' else [v,*common] for v in
                ('sxml','no','no','','XTDE1390','XTDE1390','')]
    actual=targets(app/'sheet',names)
    assert actual==expected,(actual,expected)
    (app/'app.xml').write_text(manifest.format('<query source="main.xq"/>'))
    (app/'main.xq').write_text('''declare variable $s external;
       let $p := system-properties#0() return (string($p(QName('',$s))),
         string(map:contains($p,QName('http://www.w3.org/1999/XSL/Transform','version'))),
         string($p?#xpath-version instance of xs:decimal))''')
    make(app, app/'query', 'checked')
    assert targets(app/'query',['supports-dynamic-xquery','product-name','schema-aware']) == [
        [v,'false','true'] for v in ['false','sxml','false']]
    print('XQuery and XSLT report the closed application profile, including captured function calls, on C, JS and Wasm')
