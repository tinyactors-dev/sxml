<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:mode on-no-match="shallow-copy"/>
  <xsl:key name="strings" match="pool/entry" use="@text"/>
  <xsl:template match="/"><xsl:apply-templates select="draft/program"/></xsl:template>
  <xsl:template match="program//string">
    <literal value="{exactly-one(key('strings',string(@value)))/@ref}"/>
  </xsl:template>
  <xsl:key name="tables" match="pool/table" use="@name"/>
  <xsl:template match="program//table-ref">
    <literal value="{exactly-one(key('tables',string(@name)))/@ref}"/>
  </xsl:template>
</xsl:stylesheet>
