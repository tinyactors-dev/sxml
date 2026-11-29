transform({
  'stylesheet-text': '<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:template match="/"><xsl:message terminate="yes">stop</xsl:message></xsl:template>
  </xsl:stylesheet>',
  'source-node': document{<a/>}
})
