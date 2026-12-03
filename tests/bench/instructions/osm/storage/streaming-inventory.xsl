<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xsl:mode streamable="yes"/>
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:iterate select="osm/*">
      <xsl:param name="nodes" as="xs:integer" select="0"/>
      <xsl:param name="ways" as="xs:integer" select="0"/>
      <xsl:param name="relations" as="xs:integer" select="0"/>
      <xsl:on-completion
        select="string-join(('nodes=' || $nodes, 'ways=' || $ways, 'relations=' || $relations), '&#10;')"/>
      <xsl:next-iteration>
        <xsl:with-param name="nodes" select="$nodes + (if (self::node) then 1 else 0)"/>
        <xsl:with-param name="ways" select="$ways + (if (self::way) then 1 else 0)"/>
        <xsl:with-param name="relations" select="$relations + (if (self::relation) then 1 else 0)"/>
      </xsl:next-iteration>
    </xsl:iterate>
  </xsl:template>
</xsl:stylesheet>
