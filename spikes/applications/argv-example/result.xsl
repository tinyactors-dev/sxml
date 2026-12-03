<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:template match="events">
    <xsl:choose>
      <xsl:when test="diagnostic">
        <xsl:sequence select="diagnostic[1]"/>
      </xsl:when>
      <xsl:otherwise>
        <options verbose="{exists(verbose)}" jobs="{(@default-jobs, jobs/@value)[last()]}">
          <xsl:sequence select="file"/>
        </options>
      </xsl:otherwise>
    </xsl:choose>
  </xsl:template>
</xsl:stylesheet>
