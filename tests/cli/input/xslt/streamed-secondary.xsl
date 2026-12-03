<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template name="xsl:initial-template">
    <xsl:source-document href="../books.xml" streamable="yes">
      <xsl:value-of select="count(catalog/book)"/>
    </xsl:source-document>
  </xsl:template>
</xsl:stylesheet>
