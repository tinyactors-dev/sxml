<xsl:stylesheet xmlns:xsl="http://www.w3.org/1999/XSL/Transform" version="4.0">
  <xsl:accumulator name="left" initial-value="1">
    <xsl:accumulator-rule match="book" select="$value"/>
  </xsl:accumulator>
  <xsl:accumulator name="right" initial-value="2">
    <xsl:accumulator-rule match="book" select="$value"/>
  </xsl:accumulator>
  <xsl:template match="/">
    <xsl:variable name="a" as="document-node()">
      <xsl:source-document href="../books.xml" use-accumulators="left">
        <xsl:sequence select="."/>
      </xsl:source-document>
    </xsl:variable>
    <xsl:variable name="b" as="document-node()">
      <xsl:source-document href="../books.xml" use-accumulators="right">
        <xsl:sequence select="."/>
      </xsl:source-document>
    </xsl:variable>
    <result>
      <xsl:value-of select="$a is $b"/>
      <xsl:value-of select="$a ! accumulator-after('left')"/>
      <xsl:value-of select="$b ! accumulator-after('right')"/>
    </result>
  </xsl:template>
</xsl:stylesheet>