<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:mode name="titles" visibility="public"/>
  <xsl:template match="/">
    <xsl:value-of select="function-available('apply-templates', 1),
                          function-available('apply-templates', 2),
                          apply-templates(catalog/book[1], {'mode': #titles}),
                          system-properties()?(#xsl:version),
                          system-property('xsl:supports-binary-library'),
                          system-property('xsl:supports-file-library'),
                          system-property('xsl:supports-arithmetic-mode-decimal')"
                  separator="|"/>
    <xsl:text>&#10;</xsl:text>
    <xsl:for-each-group select="catalog/book" group-by="@id">
      <xsl:call-template name="group"/>
    </xsl:for-each-group>
    <xsl:analyze-string select="'order 4711'" regex="order (?&lt;id&gt;\d+)">
      <xsl:matching-substring>
        <xsl:value-of select="regex-group(1), regex-group('id')" separator="|"/>
      </xsl:matching-substring>
    </xsl:analyze-string>
    <xsl:text>&#10;</xsl:text>
    <xsl:value-of select="(fn(){string(current-output-uri())})(),
                          ends-with(string(current-output-uri()), 'out.txt')" separator="|"/>
  </xsl:template>
  <xsl:template match="book" mode="titles"><xsl:value-of select="title"/></xsl:template>
  <xsl:template name="group">
    <xsl:value-of select="count(current-group()), current-grouping-key(), count((current-group#0)())" separator="|"/>
    <xsl:text>&#10;</xsl:text>
  </xsl:template>
</xsl:stylesheet>
