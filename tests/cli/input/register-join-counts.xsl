<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:variable name="auctions" select="/site/closed_auctions/closed_auction"/>
    <xsl:sequence select="sum(for $p in /site/people/person
      return count($auctions[buyer/@person = $p/@id]))"/>
  </xsl:template>
</xsl:stylesheet>
