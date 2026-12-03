<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:template match="program"><code><xsl:apply-templates/></code></xsl:template>
  <xsl:template match="block"><scope><xsl:apply-templates/></scope></xsl:template>
  <xsl:template match="constant"><xsl:apply-templates select="expr"/><const name="{name}"/></xsl:template>
  <xsl:template match="binding"><xsl:apply-templates select="expr"/><bind name="{name}"/></xsl:template>
  <xsl:template match="assign"><xsl:apply-templates select="expr"/><store name="{name}"/></xsl:template>
  <xsl:template match="finish"><xsl:apply-templates select="expr"/><done/></xsl:template>
  <xsl:template match="branch"><xsl:apply-templates select="expr"/><when><xsl:apply-templates select="consequent"/></when></xsl:template>
  <xsl:template match="loop"><repeat><xsl:apply-templates select="expr"/><guard/><xsl:apply-templates select="block"/></repeat></xsl:template>
  <xsl:template match="each"><xsl:apply-templates select="expr"/><foreach name="{name}"><xsl:apply-templates select="block"/></foreach></xsl:template>
  <xsl:template match="expr"><xsl:apply-templates/></xsl:template>
  <xsl:template match="chain"><xsl:apply-templates/></xsl:template>
  <xsl:template match="group"><xsl:apply-templates/></xsl:template>
  <xsl:template match="equal"><xsl:apply-templates/><eq/></xsl:template>
  <xsl:template match="negate"><xsl:apply-templates/><not/></xsl:template>
  <xsl:template match="variable"><load name="{name}"/></xsl:template>
  <xsl:template match="string"><str value="{text}"/></xsl:template>
  <xsl:template match="integer"><int value="{digits}"/></xsl:template>
  <xsl:template match="field"><str value="{name}"/><get/></xsl:template>
  <xsl:template match="index"><xsl:apply-templates/><get/></xsl:template>
  <xsl:template match="array"><array/><xsl:for-each select="expr"><xsl:apply-templates select="."/><append/></xsl:for-each></xsl:template>
  <xsl:template match="record"><record/><xsl:apply-templates/></xsl:template>
  <xsl:template match="pair"><str value="{name}"/><xsl:apply-templates select="expr"/><put/></xsl:template>
  <xsl:template match="request"><xsl:apply-templates select="expr"/><request name="{name}"/></xsl:template>
  <xsl:template match="contains"><xsl:apply-templates/><includes/></xsl:template>
  <xsl:template match="append"><xsl:apply-templates/><append/></xsl:template>
  <xsl:template match="length"><xsl:apply-templates/><size/></xsl:template>
  <xsl:template match="consequent"><scope><xsl:apply-templates/></scope></xsl:template>
  <xsl:template match="fallback"><if-null><xsl:apply-templates/></if-null></xsl:template>
  <xsl:template match="unique"><xsl:apply-templates/><unique/></xsl:template>
  <xsl:template match="projection"><collect name="{name}"><xsl:apply-templates select="expr"/></collect></xsl:template>
  <xsl:template match="selection"><select name="{name}"><xsl:apply-templates select="expr"/></select></xsl:template>
  <xsl:template match="shorthand"><str value="{name}"/><load name="{name}"/><put/></xsl:template>
</xsl:stylesheet>
