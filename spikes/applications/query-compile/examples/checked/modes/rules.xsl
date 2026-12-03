<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:mode on-no-match="deep-skip"/><xsl:mode name="refs" on-no-match="deep-skip"/>
  <xsl:template match="/"><xsl:apply-templates select="article/cite" mode="refs"/></xsl:template>
  <xsl:template match="cite" mode="refs"><xsl:sequence select="'missing'"/></xsl:template>
  <xsl:template match="cite[@ref]" mode="refs"><xsl:sequence select="normalize-space(@ref)"/></xsl:template>
</xsl:stylesheet>
