<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:template name="xsl:initial-template">
    <inventory>
      <xsl:for-each select="1 to 140"><part sku="{.}"/></xsl:for-each>
    </inventory>
  </xsl:template>
</xsl:stylesheet>
