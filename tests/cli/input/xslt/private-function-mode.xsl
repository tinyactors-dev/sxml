<xsl:stylesheet xmlns:xsl="http://www.w3.org/1999/XSL/Transform" version="4.0">
  <xsl:mode name="internal"/>
  <xsl:template match="/">
    <xsl:value-of select="apply-templates(catalog/book, {'mode': #internal})"/>
  </xsl:template>
  <xsl:template match="book" mode="internal">private</xsl:template>
</xsl:stylesheet>
