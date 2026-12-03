<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema"
                xmlns:array="http://www.w3.org/2005/xpath-functions/array"
                xmlns:exi="urn:sxml:exi" xmlns:p="urn:sxml:example:indexed-pages"
                exclude-result-prefixes="#all">
  <xsl:param name="key" as="xs:string" select="'id'"/>
  <xsl:param name="page-size" as="xs:integer" select="1024"/>
  <xsl:param name="codec" as="xs:string" select="'xml'"/>
  <xsl:param name="profile" as="xs:string" select="'generic'"/>
  <xsl:variable name="key-name" select="QName('', $key)"/>
  <xsl:variable name="method" select="if ($codec = 'exi') then 'exi:exi' else 'xml'"/>
  <xsl:mode streamable="yes"/>
  <xsl:output method="xml" indent="no"/>

  <xsl:function name="p:entry" as="element(entry)">
    <xsl:param name="records" as="element()+"/>
    <xsl:param name="number" as="xs:integer"/>
    <entry href="page-{$number}.{$codec}" count="{count($records)}">
      <xsl:if test="$profile = 'osm'">
        <xsl:attribute name="primary" select="count($records[self::way][tag[@k='highway'][@v='primary']])"/>
      </xsl:if>
      <xsl:for-each-group select="$records" group-by="node-name(.)">
        <xsl:variable name="keys" select="current-group()/@*[node-name(.) = $key-name] ! xs:integer(.)"/>
        <range name="{local-name-from-QName(current-grouping-key())}"
               ns="{namespace-uri-from-QName(current-grouping-key())}" min="{min($keys)}" max="{max($keys)}"/>
      </xsl:for-each-group>
    </entry>
  </xsl:function>

  <xsl:template match="/">
    <xsl:assert test="$page-size ge 1 and $page-size le 8192 and $codec = ('xml', 'exi')
                      and $profile = ('generic', 'osm')"/>
    <index version="1" key="{$key}" codec="{$codec}" profile="{$profile}">
      <xsl:iterate select="*/*[@*[node-name(.) = $key-name]]">
        <xsl:param name="batch" as="array(element())" select="[]"/>
        <xsl:param name="number" as="xs:integer" select="0"/>
        <xsl:on-completion>
          <xsl:if test="array:size($batch) gt 0">
            <xsl:result-document href="page-{$number}.{$codec}" method="{$method}" indent="no">
              <page><xsl:sequence select="$batch?*"/></page>
            </xsl:result-document>
            <xsl:sequence select="p:entry($batch?*, $number)"/>
          </xsl:if>
        </xsl:on-completion>
        <xsl:variable name="next" select="array:append($batch, snapshot(.))"/>
        <xsl:choose>
          <xsl:when test="array:size($next) eq $page-size">
            <xsl:result-document href="page-{$number}.{$codec}" method="{$method}" indent="no">
              <page><xsl:sequence select="$next?*"/></page>
            </xsl:result-document>
            <xsl:sequence select="p:entry($next?*, $number)"/>
            <xsl:next-iteration>
              <xsl:with-param name="batch" select="[]"/>
              <xsl:with-param name="number" select="$number + 1"/>
            </xsl:next-iteration>
          </xsl:when>
          <xsl:otherwise>
            <xsl:next-iteration><xsl:with-param name="batch" select="$next"/></xsl:next-iteration>
          </xsl:otherwise>
        </xsl:choose>
      </xsl:iterate>
    </index>
  </xsl:template>
</xsl:stylesheet>
