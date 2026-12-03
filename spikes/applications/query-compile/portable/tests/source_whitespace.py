"""Exercise whitespace preparation for source trees, packaged documents and fresh trees."""
import json
from pathlib import Path
import tempfile
from xml.etree import ElementTree as E

from check import COMPILER, SXML, execute, targets
from checked import compile_all
from xslt40 import source_tape

documents = [
    '<r xmlns:a="urn:a"> <p> &#9;</p><a:p> </a:p><a:q>  </a:q><q>  </q> </r>',
    '<r xml:space="preserve"> <p> </p><r xml:space="default"> <p> </p><q>  </q> </r> </r>',
    '<r> \t<!--x-->a𐀀<p>x</p> &#13; <?hello x?><r>猫 </r> z </r>',
    '<r><p>x</p><q>y</q></r>',
]
ns = 'xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:a="urn:a"'
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    sheet = work/'main.xsl'
    bundle = work/'bundle.xml'
    bundle.write_text(documents[0])
    (work/'base.xsl').write_text(f'<xsl:stylesheet version="3.0" {ns}><xsl:preserve-space elements="q a:q"/></xsl:stylesheet>')
    sheet.write_text(f'''<xsl:stylesheet version="3.0" {ns}>
      <xsl:import href="base.xsl"/>
      <xsl:strip-space elements="*"/>
      <xsl:preserve-space elements="a:* *:p"/>
      <xsl:strip-space elements="a:p"/>
      <xsl:template match="/">
        <xsl:variable name="fresh"><f><xsl:text> </xsl:text></f></xsl:variable>
        <xsl:sequence select="string(.), count(//text())!string(.), //text()!string(.),
           //*!string(.), //text()/parent::*!name(.), string(doc('bundle.xml')),
           string(doc('bundle.xml') is doc('bundle.xml')), string($fresh), string(parse-xml('&lt;r> &lt;/r>'))"/>
      </xsl:template></xsl:stylesheet>''')
    contract = E.parse(COMPILER/'portable/tree.xml')
    E.SubElement(contract.find('.//record'), 'field', name='prefix', type='string')
    entry = contract.find('query')
    entry.tag = 'stylesheet'
    entry.set('source', sheet.name)
    contract.write(work/'app.xml')
    out = work/'out'
    compile_all(work, out)
    expected, inputs = [], []
    oracle, source = work/'oracle.xq', work/'input.xml'
    observation = work/'observe.xsl'
    observation.write_text(f'''<xsl:stylesheet version="3.0" {ns}><xsl:import href="main.xsl"/>
        <xsl:template match="/"><xsl:variable name="raw" as="item()*"><xsl:apply-imports/></xsl:variable>
        <xsl:sequence select="serialize(array{{$raw}},map{{'method':'json'}})"/></xsl:template>
        </xsl:stylesheet>''')
    for xml in documents:
        source.write_text(xml)
        inputs.append(source_tape(source, oracle))
        expected.append(json.loads(execute([SXML,'transform','--method=text',observation,source])))
    bundle.unlink()
    got = targets(out, inputs)
    assert expected == got, (expected, got)
    assert expected[0][0] == ' \t  ' and expected[0][-3:] == ['true',' ',' '], expected[0]
    print('4 source trees, packaged doc(), fresh trees, wildcard priorities and inherited xml:space agreed on C, JS and Wasm')
