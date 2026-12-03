<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:array="http://www.w3.org/2005/xpath-functions/array" xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xsl:output method="json"/><xsl:param name="b" as="array(*)" required="yes"/>
  <xsl:template match="/">
    <xsl:choose>
      <xsl:when test="array:size($b) lt 9"><xsl:sequence select="map{'needed':9 - array:size($b),'length':0,'kind':0,'flags':0,'stream':0}"/></xsl:when>
      <xsl:otherwise><xsl:sequence select="map{'needed':0,'length':($b(1)*256+$b(2))*256+$b(3),'kind':$b(4),'flags':$b(5),
          'stream':((($b(6) mod 128)*256+$b(7))*256+$b(8))*256+$b(9)}"/></xsl:otherwise>
    </xsl:choose>
  </xsl:template>
</xsl:stylesheet>
