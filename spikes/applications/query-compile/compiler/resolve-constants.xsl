<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:mode on-no-match="shallow-copy"/>
  <xsl:key name="strings" match="pool/entry" use="@text"/>
  <xsl:template match="/"><xsl:apply-templates select="draft/program"/></xsl:template>
  <xsl:template match="program//string">
    <literal value="{exactly-one(key('strings',string(@value)))/@ref}"/>
  </xsl:template>
  <xsl:key name="documents" match="pool/document" use="@uri"/>
  <xsl:template match="document-request">
    <xsl:variable name="d" select="exactly-one(key('documents',string(@uri)))"/>
    <xsl:choose>
      <xsl:when test="@available='true'"><literal value="{xs:integer($d/@available='true')}" xmlns:xs="http://www.w3.org/2001/XMLSchema"/></xsl:when>
      <xsl:when test="$d/@available='true'"><literal value="{$d/@ref}"/></xsl:when>
      <xsl:otherwise><fail><literal value="179"/></fail></xsl:otherwise>
    </xsl:choose>
  </xsl:template>
  <xsl:key name="tables" match="pool/table" use="@name"/>
  <xsl:template match="program//table-ref">
    <literal value="{exactly-one(key('tables',string(@name)))/@ref}"/>
  </xsl:template>
  <xsl:template match="error-ref">
    <xsl:variable name="ref" select="."/>
    <xsl:variable name="entry" select="exactly-one(/draft/program/errors/error[@uri=$ref/@uri and @name=$ref/@name])"/>
    <literal value="{($entry/alias[@prefix=$ref/@prefix]/@code,$entry/@code)[1]}"/>
  </xsl:template>
  <xsl:template match="error-matches">
    <xsl:variable name="test" select="."/>
    <xsl:call-template name="match-codes">
      <xsl:with-param name="codes" select="/draft/program/errors/error[not($test/@uri) or @uri=$test/@uri][not($test/@name) or @name=$test/@name]/(@code|alias/@code)"/>
      <xsl:with-param name="value" select="*"/>
    </xsl:call-template>
  </xsl:template>
  <xsl:template name="match-codes">
    <xsl:param name="codes"/><xsl:param name="value"/>
    <xsl:choose>
      <xsl:when test="empty($codes)"><literal value="0"/></xsl:when>
      <xsl:when test="count($codes)=1"><eq><xsl:sequence select="$value"/><literal value="{$codes}"/></eq></xsl:when>
      <xsl:otherwise>
        <xsl:variable name="mid" select="count($codes) idiv 2"/>
        <not><and><xsl:for-each select="(true(),false())"><not>
          <xsl:call-template name="match-codes">
            <xsl:with-param name="codes" select="if (.) then subsequence($codes,1,$mid) else subsequence($codes,$mid+1)"/>
            <xsl:with-param name="value" select="$value"/>
          </xsl:call-template>
        </not></xsl:for-each></and></not>
      </xsl:otherwise>
    </xsl:choose>
  </xsl:template>
</xsl:stylesheet>
