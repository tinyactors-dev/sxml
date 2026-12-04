<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:template match="/">
    <xsl:variable name="texts" select="/*/*/text()"/>
    <xsl:variable name="blank" as="text()"><xsl:value-of select="''"/></xsl:variable>
    <xsl:variable name="nodes" as="text()">
      <xsl:value-of select="($blank,$texts,$blank)" separator="|"/>
    </xsl:variable>
    <xsl:variable name="mixed" as="text()">
      <xsl:value-of select="($texts,$blank,'x',$texts,$blank,'y')" separator="|"/>
    </xsl:variable>
    <xsl:variable name="elements" as="text()">
      <xsl:value-of select="(/*/*,$blank,/*/*)" separator="|"/>
    </xsl:variable>
    <xsl:sequence select="(string($nodes),string($mixed),string($elements))"/>
  </xsl:template>
</xsl:stylesheet>
