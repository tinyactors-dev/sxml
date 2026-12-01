<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:sequence select="count(/catalog/book)"/>
  </xsl:template>
</xsl:stylesheet>
