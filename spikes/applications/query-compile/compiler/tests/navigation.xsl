<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:template match="/">
    <xsl:for-each select="r/descendant::*[@id]">
      <xsl:sequence select="concat(position(), ':', string(@id), ':', string(.))"/>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
