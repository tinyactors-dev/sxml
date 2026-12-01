<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:variable name="hex" select="'0123456789ABCDEF'"/>

  <xsl:template match="module">
    <xsl:apply-templates select="function/string"/>
    <xsl:text>&#10;</xsl:text>
    <xsl:apply-templates select="function"/>
  </xsl:template>

  <xsl:template match="string">
    <xsl:value-of select="concat('@', @id, ' = private unnamed_addr constant [', @size, ' x i8] c&quot;')"/>
    <xsl:for-each select="byte">
      <xsl:value-of select="concat('\', substring($hex, (. idiv 16) + 1, 1),
                                       substring($hex, (. mod 16) + 1, 1))"/>
    </xsl:for-each>
    <xsl:text>"&#10;</xsl:text>
  </xsl:template>

  <xsl:template match="function">
    <xsl:value-of select="concat('define ', @returns, ' @', @name, '() {', '&#10;')"/>
    <xsl:apply-templates select="return"/>
    <xsl:text>}&#10;&#10;</xsl:text>
  </xsl:template>

  <xsl:template match="return">
    <xsl:value-of select="concat('  ret ', @type, ' ', @value, '&#10;')"/>
  </xsl:template>
</xsl:stylesheet>
