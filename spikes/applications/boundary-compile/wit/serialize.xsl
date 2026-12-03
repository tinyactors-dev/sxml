<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:strip-space elements="*"/>

  <xsl:template match="package">
    <xsl:text>package </xsl:text><xsl:value-of select="concat(@namespace, ':', @name, ';&#10;')"/>
    <xsl:apply-templates/>
  </xsl:template>
  <xsl:template match="interface | world | resource">
    <xsl:value-of select="concat(local-name(), ' ', @name, ' {&#10;')"/>
    <xsl:apply-templates/><xsl:text>}&#10;</xsl:text>
  </xsl:template>
  <xsl:template match="import | export">
    <xsl:value-of select="concat(local-name(), ' ', @name, ';&#10;')"/>
  </xsl:template>
  <xsl:template match="enumeration | record | variant | use">
    <xsl:choose>
      <xsl:when test="self::use"><xsl:value-of select="concat('use ', @source, '.{')"/></xsl:when>
      <xsl:otherwise><xsl:value-of select="concat(if (self::enumeration) then 'enum' else local-name(), ' ', @name, ' {')"/></xsl:otherwise>
    </xsl:choose>
    <xsl:call-template name="list"/>
    <xsl:value-of select="if (self::use) then '};&#10;' else '}&#10;'"/>
  </xsl:template>
  <xsl:template name="list">
    <xsl:for-each select="*">
      <xsl:if test="position() gt 1"><xsl:text>, </xsl:text></xsl:if><xsl:apply-templates select="."/>
    </xsl:for-each>
  </xsl:template>
  <xsl:template match="item"><xsl:value-of select="@name"/></xsl:template>
  <xsl:template match="field"><xsl:value-of select="concat(@name, ': ')"/><xsl:apply-templates/></xsl:template>
  <xsl:template match="arm">
    <xsl:value-of select="@name"/><xsl:if test="type"><xsl:text>(</xsl:text><xsl:apply-templates/><xsl:text>)</xsl:text></xsl:if>
  </xsl:template>
  <xsl:template match="type">
    <xsl:value-of select="@name"/><xsl:if test="type"><xsl:text>&lt;</xsl:text><xsl:call-template name="list"/><xsl:text>&gt;</xsl:text></xsl:if>
  </xsl:template>
  <xsl:template match="function | constructor">
    <xsl:value-of select="if (self::constructor) then 'constructor' else concat(@name, ': func')"/>
    <xsl:apply-templates/><xsl:text>;&#10;</xsl:text>
  </xsl:template>
  <xsl:template match="params"><xsl:text>(</xsl:text><xsl:call-template name="list"/><xsl:text>)</xsl:text></xsl:template>
  <xsl:template match="returns"><xsl:text> -&gt; </xsl:text><xsl:apply-templates/></xsl:template>
</xsl:stylesheet>
