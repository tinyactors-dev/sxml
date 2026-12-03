"""Exercise XML construction and stylesheet regex context on runtime strings."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import make, reference, targets
from coverage import BIND, compare

with TemporaryDirectory() as tmp:
    query = BIND + r"""
    for $tree in (analyze-string($s(1),'((a)(b)?)+()'),
                  analyze-string($s(1),'(?<first>a)(?=(?<next>.)?)'))
    return (string(empty($tree/parent::node())), string($tree),
            for $n in $tree/descendant-or-self::* return
            string-join((local-name($n),local-name($n/parent::*),string($n/@nr),
                         string($n/@name),string($n/@position),string($n/@value),string($n)),'/'))
    """
    compare(Path(tmp), 'analyze-tree', query, [[s] for s in ('𐐷aba','', 'abbba', 'aa猫', 'a')])

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="main.xsl"/></application>')
    (app/'main.xsl').write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
        xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:map="http://www.w3.org/2005/xpath-functions/map">
      <xsl:param name="text" as="xs:string"/>
      <xsl:template match="/">
        <xsl:analyze-string select="$text" regex="(?&lt;first>a+)(b)?">
          <xsl:matching-substring><xsl:sequence select="string-join((position(),last(),.,
              regex-group(0),regex-group('first'),map:contains(regex-groups(),2)), '/')"/></xsl:matching-substring>
          <xsl:non-matching-substring><xsl:sequence select="string-join((position(),last(),.,
              map:size(regex-groups())), '/')"/></xsl:non-matching-substring>
        </xsl:analyze-string>
      </xsl:template></xsl:stylesheet>''')
    inputs = ['', 'a', '𐐷aab+aa猫a', '🍌猫', 'a\nb']
    expected = [reference(app,[text],app) for text in inputs]
    make(app, app/'out', 'checked')
    assert targets(app/'out', inputs) == expected
    print('Stylesheet regex context, gaps, and segment positions matched SXML on three targets', flush=True)
