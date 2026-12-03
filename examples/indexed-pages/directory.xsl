<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema" exclude-result-prefixes="#all">
  <xsl:param name="entries-per-block" as="xs:integer" select="64"/>
  <xsl:output method="xml" indent="no"/>
  <xsl:template match="/index">
    <index version="2">
      <xsl:sequence select="@* except @version"/>
      <xsl:for-each-group select="entry" group-adjacent="(position() - 1) idiv $entries-per-block">
        <xsl:variable name="href" select="'directory-' || current-grouping-key() || '.xml'"/>
        <xsl:variable name="entries" select="current-group()"/>
        <xsl:result-document href="{$href}"><entries><xsl:sequence select="$entries"/></entries></xsl:result-document>
        <block href="{$href}" count="{count($entries)}" primary="{sum($entries/@primary ! xs:integer(.))}">
          <xsl:for-each-group select="$entries/range" group-by="QName(@ns, @name)">
            <range name="{local-name-from-QName(current-grouping-key())}"
                   ns="{namespace-uri-from-QName(current-grouping-key())}"
                   min="{min(current-group()/@min ! xs:integer(.))}"
                   max="{max(current-group()/@max ! xs:integer(.))}"/>
          </xsl:for-each-group>
        </block>
      </xsl:for-each-group>
    </index>
  </xsl:template>
</xsl:stylesheet>
