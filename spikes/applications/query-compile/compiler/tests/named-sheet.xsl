<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:f="urn:demo">
<xsl:param name="s" as="xs:integer*" required="yes"/>
<xsl:function name="f:adjust" as="xs:integer"><xsl:param name="x" as="xs:integer"/><xsl:sequence select="$x + count($s)"/></xsl:function>
<xsl:template name="f:start"><xsl:for-each select="$s"><xsl:if test="position() ne last()"><xsl:sequence select="f:adjust(.)"/></xsl:if></xsl:for-each></xsl:template>
<xsl:template match="/"><xsl:sequence select="999"/></xsl:template>
</xsl:stylesheet>
