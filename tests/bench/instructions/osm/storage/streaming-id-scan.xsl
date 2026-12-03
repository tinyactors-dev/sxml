<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xsl:mode streamable="yes"/>
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="count(osm/node[xs:integer(@id) mod 97 = 0])"/>
  </xsl:template>
</xsl:stylesheet>
