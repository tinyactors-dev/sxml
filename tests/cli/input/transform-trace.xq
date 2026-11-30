let $stylesheet :=
  <xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
    <xsl:template name="xsl:initial-template">
      <xsl:sequence select="trace(42, 'stylesheet trace')"/>
    </xsl:template>
  </xsl:stylesheet>
return (
  transform({'stylesheet-node': $stylesheet, 'enable-trace': false(),
             'delivery-format': 'raw'})?output,
  transform({'stylesheet-node': $stylesheet, 'enable-trace': true(),
             'delivery-format': 'raw'})?output,
  trace(43, 'caller trace')
)
