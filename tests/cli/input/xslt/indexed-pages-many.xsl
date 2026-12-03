<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema" exclude-result-prefixes="#all">
  <xsl:param name="count" as="xs:integer" select="140"/>
  <xsl:template name="xsl:initial-template">
    <inventory>
      <xsl:for-each select="1 to $count"><part sku="{.}"/></xsl:for-each>
    </inventory>
  </xsl:template>
</xsl:stylesheet>
