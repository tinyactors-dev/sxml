<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:map="http://www.w3.org/2005/xpath-functions/map">
  <xsl:output method="json"/>
  <xsl:template match="/">
    <xsl:if test="empty(article)"><xsl:message terminate="yes">Expected an article document.</xsl:message></xsl:if>
    <xsl:variable name="items" as="map(*)*">
      <xsl:for-each select="/article//cite | /article//definition">
        <xsl:variable name="key" select="if (self::cite) then @ref else @id"/>
        <xsl:if test="empty($key)"><xsl:message terminate="yes">Expected cite/@ref or definition/@id.</xsl:message></xsl:if>
        <xsl:sequence select="map{'role':local-name(), 'key':string($key), 'ordinal':position()}"/>
      </xsl:for-each>
    </xsl:variable>
    <xsl:sequence select="map{
      'definitions':array{$items[?role='definition'] ! map:remove(.,'role')},
      'citations':array{$items[?role='cite'] ! map:remove(.,'role')}
    }"/>
  </xsl:template>
</xsl:stylesheet>
