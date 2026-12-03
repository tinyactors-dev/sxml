"""Compare stylesheet key lookup on independent trees created from runtime strings."""
from pathlib import Path
from tempfile import TemporaryDirectory
from check import make, reference, targets

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="main.xsl"/></application>')
    (app/'main.xsl').write_text('''<xsl:stylesheet version="4.0"
        xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema"
        xmlns:map="http://www.w3.org/2005/xpath-functions/map" xmlns:k="urn:test:key">
      <xsl:param name="words" as="xs:string"/>
      <xsl:key name="k:word" match="w" use="@v"/>
      <xsl:key name="folded" match="w" use="@v"
        collation="http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive"/>
      <xsl:key name="pair" match="w" use="(@v, xs:integer(@i) mod 2)" composite="yes"/>
      <xsl:key name="cycle" match="w" use="key('cycle','x')"/>
      <xsl:template match="/">
        <xsl:variable name="one" as="document-node()"><xsl:document><r>
          <xsl:for-each select="tokenize($words)"><w v="{.}" i="{position()}"/></xsl:for-each>
        </r></xsl:document></xsl:variable>
        <xsl:variable name="two" as="document-node()"><xsl:document><r><w v="a" i="42"/></r></xsl:document></xsl:variable>
        <xsl:for-each select="($one,$two,$one)">
          <xsl:sequence select="string-join(key(QName('urn:test:key','k:word'),'a')/@i,','),
               string-join(key('folded','A')/@i,','), string-join(key('pair',('a',1.0))/@i,','),
               string(map:size(map-for-key('Q{urn:test:key}word')))"/>
        </xsl:for-each>
        <xsl:for-each select="1 to 2"><xsl:try><xsl:sequence select="count(key('cycle','x',$two))!string(.)"/>
          <xsl:catch xmlns:err="http://www.w3.org/2005/xqt-errors"><xsl:sequence select="local-name-from-QName($err:code)"/></xsl:catch></xsl:try></xsl:for-each>
      </xsl:template></xsl:stylesheet>''')
    inputs = ['', 'a', 'a A a a 猫', 'x a A A', ' '.join(['a','A','b','c'] * 12)]
    expected = [reference(app,[s],app) for s in inputs]
    assert expected[2][:4] == ['1,3,4','1,2,3,4','1,3','3'], expected[2]
    assert all(row[-2:] == ['XTDE0640'] * 2 for row in expected)
    make(app, app/'out', 'checked')
    actual = targets(app/'out', inputs)
    assert actual == expected, [(s,a,e) for s,a,e in zip(inputs,actual,expected) if a!=e]
    print('5 runtime populations matched SXML across three targets, including independent document indexes and repeated cycle errors')
