<xsl:stylesheet version="4.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema"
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
      <xsl:for-each-group select="*/*[@*[node-name(.) = $key-name]]"
                          group-adjacent="(position() - 1) idiv $page-size">
        <xsl:variable name="records" select="current-group() ! copy-of(.)"/>
        <xsl:variable name="number" select="current-grouping-key()"/>
        <xsl:result-document href="page-{$number}.{$codec}" method="{$method}" indent="no">
          <page><xsl:sequence select="$records"/></page>
        </xsl:result-document>
        <xsl:sequence select="p:entry($records, $number)"/>
      </xsl:for-each-group>
    </index>
  </xsl:template>
</xsl:stylesheet>
