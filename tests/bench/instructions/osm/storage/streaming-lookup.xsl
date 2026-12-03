<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xsl:param name="id" as="xs:string" required="yes"/>
  <xsl:mode streamable="yes"/>
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:value-of select="(osm/node[@id = $id]/@id)[1]"/>
  </xsl:template>
</xsl:stylesheet>
