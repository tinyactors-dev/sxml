<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  exclude-result-prefixes="xs">
  <xsl:output method="xml" indent="yes" omit-xml-declaration="yes"/>

  <xsl:template match="/">
    <report>
      <xsl:apply-templates select="orders/order[xs:integer(@quantity) ge 3]"/>
    </report>
  </xsl:template>

  <xsl:template match="order">
    <line order="{@id}">
      <xsl:value-of select="xs:integer(@quantity) * xs:decimal(@unit-price)"/>
    </line>
  </xsl:template>
</xsl:stylesheet>
