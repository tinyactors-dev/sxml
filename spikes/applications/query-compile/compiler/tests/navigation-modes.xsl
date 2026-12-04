<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:m="urn:tree-modes">
  <xsl:mode on-no-match="deep-skip"/>
  <xsl:mode name="m:inspect" on-no-match="deep-skip"/>
  <xsl:template match="/"><xsl:sequence select="'default'"/><xsl:apply-templates select="r/*" mode="m:inspect"/></xsl:template>
  <xsl:template match="/" mode="m:inspect"><xsl:sequence select="'named'"/><xsl:apply-templates select="r/*" mode="#current"/></xsl:template>
  <xsl:template match="x" mode="m:inspect"><xsl:sequence select="concat('x',position(),':',last())"/></xsl:template>
  <xsl:template match="x[@id]" mode="m:inspect">
    <xsl:sequence select="concat('id=',normalize-space(@id))"/>
    <xsl:sequence select="child::*[parent::* is current()] ! concat('child=',local-name(.))"/>
    <xsl:apply-templates select="*" mode="#current"/>
  </xsl:template>
</xsl:stylesheet>
