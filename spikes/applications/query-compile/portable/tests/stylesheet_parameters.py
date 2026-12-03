"""Bind typed static stylesheet parameters before use-when and standard-library linkage."""
from pathlib import Path
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as E
from check import make, targets

with TemporaryDirectory() as tmp:
    app = Path(tmp)
    (app/'lib.xsl').write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
     xmlns:cfg="urn:test:config" xmlns:xs="http://www.w3.org/2001/XMLSchema">
     <xsl:param name="cfg:n" static="yes" as="xs:integer" required="yes"/>
     <xsl:param name="enabled" static="yes" as="xs:boolean" required="yes"/>
     <xsl:param name="label" static="yes" as="xs:string" required="yes"/>
     <xsl:param name="q" static="yes" as="xs:QName" required="yes"/>
     <xsl:template name="unused" use-when="$cfg:n lt 0"><xsl:evaluate xpath="string(.)"/></xsl:template>
     <xsl:template name="format" use-when="$enabled"><xsl:sequence select="format-integer($cfg:n,'01')"/></xsl:template>
     <xsl:template name="format" use-when="not($enabled)"><xsl:sequence select="'off'"/></xsl:template>
     </xsl:stylesheet>''')
    (app/'main.xsl').write_text('''<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
     <xsl:include href="lib.xsl"/><xsl:param name="s"/>
     <xsl:template match="/"><xsl:call-template name="format"/><xsl:sequence select="$s||$label,expanded-QName($q)"/></xsl:template>
     </xsl:stylesheet>''')
    for enabled in (True,False):
        manifest = E.fromstring('<application><interface entry="run"><function name="run" params="string" result="seq:string"/></interface><stylesheet source="main.xsl"/></application>')
        sheet = manifest.find('stylesheet')
        for name,typ,val in [('Q{urn:test:config}n','xs:integer','7'),('enabled','xs:boolean',str(enabled).lower()),
                             ('label','xs:string','"Ł&amp;\r'),('q','xs:QName','Q{urn:other}item')]:
            E.SubElement(sheet,'static-param',{'name':name,'as':typ,'value':val})
        (app/'app.xml').write_bytes(E.tostring(manifest))
        out = app/str(enabled)
        make(app,out,'checked')
        cases = ['a','y']
        assert targets(out,cases)==[['07' if enabled else 'off',x+'"Ł&amp;\r','Q{urn:other}item'] for x in cases]
    print('Two compile-time configurations matched on C, JS and Wasm, including use-when in an included module')
