"""Select entry points on one unchanged stylesheet and preserve absent focus."""
from pathlib import Path
import tempfile
from xml.etree import ElementTree as E
from check import COMPILER, SXML, execute, targets
from checked import compile_all
from xslt40 import source_tape

with tempfile.TemporaryDirectory() as tmp:
    app=Path(tmp)
    sheet=app/'main.xsl'
    sheet.write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
        xmlns:m="urn:example" default-mode="m:other">
        <xsl:param name="p" select="'default'"/>
        <xsl:template name="m:δοκιμή"><xsl:try><xsl:sequence select="name(/*)"/>
        <xsl:catch><xsl:sequence select="'absent'"/></xsl:catch></xsl:try></xsl:template>
        <xsl:template match="/" mode="m:other"><xsl:sequence select="concat($p,'/',name(/*))"/></xsl:template>
        <xsl:template match="/" mode="#unnamed"><xsl:sequence select="'unnamed'"/></xsl:template>
        <xsl:template name="xsl:initial-template"><xsl:text>initial</xsl:text></xsl:template>
        </xsl:stylesheet>''')
    source=app/'input.xml'
    source.write_text('<tree/>')
    tape=source_tape(source,app/'tree.xq')
    for i,(selector,name,binding,expected) in enumerate([
        ('template','Q{urn:example}δοκιμή','none','absent'),
        ('template','Q{urn:example}δοκιμή','source','tree'),
        ('mode','Q{urn:example}other','source','default/tree'),
        ('mode','#default','source','default/tree'),
        ('mode','#unnamed','source','unnamed'),
    ]):
        contract=E.parse(COMPILER/'portable/tree.xml')
        E.SubElement(contract.find('.//record'),'field',name='prefix',type='string')
        function=contract.find('.//function')
        function.set('result','string')
        if binding=='none':function.set('params','u32')
        entry=contract.find('query');entry.tag='stylesheet'
        entry.set('source',sheet.name);entry.set('initial-'+selector,name);entry.set('input',binding)
        contract.write(app/'app.xml')
        execute([SXML,'validate','--schema='+str(COMPILER/'portable/application.xsd'),app/'app.xml'])
        out=app/str(i)
        compile_all(app,out)
        assert targets(out,[tape if binding=='source' else 0])==[expected],(selector,name,binding)
    print('Five named, default and unnamed stylesheet invocations preserved focus and defaults on all three targets')
