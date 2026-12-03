"""Observe XSLT conditional content and retained XDM values across real targets."""
from pathlib import Path
import tempfile
from check import make, reference, targets

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'app.xml').write_text('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="test.xsl"/></application>')
    (app/'test.xsl').write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
            xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:array="http://www.w3.org/2005/xpath-functions/array">
        <xsl:param name="text" as="xs:string"/>
        <xsl:template match="/">
            <xsl:variable name="a" select="[(), ['',$text]]"/>
            <xsl:variable name="removed" as="item()*">
                <xsl:where-populated>
                    <xsl:sequence select="($a,[],map{},map{'key':()},false(),0,xs:hexBinary(''))"/>
                    <e a="x"/><e><b/></e>
                </xsl:where-populated>
            </xsl:variable>
            <xsl:variable name="fallback" as="item()*">
                <xsl:sequence select="$a"/>
                <xsl:on-empty select="'fallback'"/>
            </xsl:variable>
            <xsl:sequence select="count($removed)!string(.), $removed[. instance of array(*)] ! string(array:size(.)),
                count($removed[. instance of map(*)])!string(.), $removed[. instance of element()] ! name(),
                $fallback[. instance of xs:string], count($fallback[. instance of array(*)])!string(.)"/>
        </xsl:template></xsl:stylesheet>''')
    inputs = ['', ' ', '🦊']
    out = app/'out'
    make(app, out, 'checked')
    expected = [reference(app, [text], app) for text in inputs]
    actual = targets(out, inputs)
    assert actual == expected, (actual, expected)
    assert expected[0] != expected[1]
    print('Nested arrays, maps, binary and scalar values and childless nodes agreed on C, JS and Wasm')
