"""Exercise XQuery-authored standard definitions from XQuery and XSLT on all targets."""
from pathlib import Path
import tempfile
from check import make, targets
from coverage import BIND, compare

query = BIND + """
let $f := pad-string#3, $text := $s?1, $o := map{'side':$s?2, 'padding':$s?3}
return (try {$f($text,8,$o)} catch * {local-name-from-QName($err:code)},
    try {trim-space($text,map{'side':$s?2})} catch * {local-name-from-QName($err:code)},
    pad-string((),2), trim-space(123),
    pad-string('🦊',5,map{QName('urn:extension','test'):7}),
    try { pad-string('x',2,map{'padding':(1,2)}) } catch * {local-name-from-QName($err:code)},
    try { trim-space('x',map{'unknown':true()}) } catch * {local-name-from-QName($err:code)},
    ['a','🦊'] || ('b','c'))"""
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    compare(work, 'standard-library', query, [
        ['\t猫 \n','end','A🦊'], [' a  b ','start','.'], ['x','both','ab'], ['','both',''],
        ['  ','invalid','-'], ['\t\r\n d\u00a0','both','◆']])
    app = work/'sheet'
    app.mkdir()
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="source.xsl"/></application>')
    (app/'source.xsl').write_text('''<xsl:stylesheet version="4.0"
       xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema">
       <xsl:param name="s" as="xs:string"/>
       <xsl:template match="/">
          <xsl:sequence select="trim-space($s), pad-string(trim-space($s),5,map{'side':'both','padding':'◆'})"/>
       </xsl:template></xsl:stylesheet>''')
    make(app,app/'out','checked')
    assert targets(app/'out',[' 猫 ','  abc  ','x  y']) == [
        ['猫','◆◆猫◆◆'], ['abc','◆abc◆'], ['x  y','x  y◆']]
    print('The same installed XQuery module implements both functions in a compiled XSLT stylesheet')
