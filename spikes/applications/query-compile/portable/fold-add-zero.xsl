<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:mode on-no-match="shallow-copy"/>
  <xsl:template match="add[*[2][self::literal[@value='0']]]">
    <xsl:apply-templates select="*[1]"/>
  </xsl:template>
</xsl:stylesheet>
