<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:template match="/">
    <xsl:apply-templates select="site/closed_auctions"/>
  </xsl:template>
  <xsl:template match="closed_auctions">
    <xsl:sequence select="count(take-while(child::closed_auction,
      function($row) { $row/buyer/@person = 'p1' }))"/>
  </xsl:template>
</xsl:stylesheet>
