<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:svg="http://www.w3.org/2000/svg"
  exclude-result-prefixes="svg">
  <xsl:output method="xml" indent="yes" omit-xml-declaration="yes"/>
  <xsl:mode on-no-match="shallow-copy"/>

  <xsl:template match="svg:symbol//svg:path/@fill[starts-with(., '#')]">
    <xsl:attribute name="fill">currentColor</xsl:attribute>
  </xsl:template>
</xsl:stylesheet>
