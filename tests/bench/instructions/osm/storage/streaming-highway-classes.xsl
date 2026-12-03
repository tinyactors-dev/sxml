<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:map="http://www.w3.org/2005/xpath-functions/map">
  <xsl:mode streamable="yes"/>
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:iterate select="osm/way/tag[@k = 'highway']">
      <xsl:param name="counts" as="map(*)" select="map{}"/>
      <xsl:on-completion select="string-join(
        for $key in sort(map:keys($counts))
        return $key || '=' || $counts($key), '&#10;')"/>
      <xsl:variable name="key" select="string(@v)"/>
      <xsl:next-iteration>
        <xsl:with-param name="counts" select="map:put($counts, $key, sum($counts($key)) + 1)"/>
      </xsl:next-iteration>
    </xsl:iterate>
  </xsl:template>
</xsl:stylesheet>
