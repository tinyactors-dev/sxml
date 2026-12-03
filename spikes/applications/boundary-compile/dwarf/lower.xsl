<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:strip-space elements="*"/>
  <xsl:param name="interface-uri" select="resolve-uri('interface.xml', static-base-uri())"/>
  <xsl:template match="reader">
    <xsl:variable name="interfaces" select="doc($interface-uri)/package/interface"/>
    <xsl:variable name="api" select="$interfaces[@name='api']"/>
    <machine parts="{string-join($interfaces[@name='sections']/enumeration[@name='section']/item/@name ! translate(.,'-','_'), ' ')}"
             kinds="{string-join($api/variant[@name='value']/arm/@name ! translate(.,'-','_'), ' ')}"
             reasons="{string-join($api/enumeration[@name='reason']/item/@name ! translate(.,'-','_'), ' ')}"
             events="{string-join($api/variant[@name='event']/arm/@name ! translate(.,'-','_'), ' ')}">
      <xsl:apply-templates/>
    </machine>
  </xsl:template>
  <xsl:template match="@* | node()">
    <xsl:copy><xsl:apply-templates select="@* | node()"/></xsl:copy>
  </xsl:template>
  <xsl:template match="form-dispatch">
    <state name="decode">
      <switch on="form">
        <xsl:apply-templates select="doc('tables/forms.xml')/forms/form"/>
        <default><fail part="info" at="start" why="unsupported_form"/></default>
      </switch>
      <yield event="attr" next="attribute"/>
    </state>
  </xsl:template>
  <xsl:template match="form">
    <case value="{@code}">
      <set name="kind" to="{translate(@value, '-', '_')}"/>
      <xsl:choose>
        <xsl:when test="@read = 'one'"><set name="value" to="1"/></xsl:when>
        <xsl:when test="@read = 'declaration'"><set name="value" to="imm"/></xsl:when>
        <xsl:when test="@read = 'string-ref'">
          <read part="info" width="off_width" into="value"/>
          <seek part="{@section}" to="value"/><set name="part_id" to="{@section}"/>
          <read part="{@section}" kind="cstring" into="length"/>
        </xsl:when>
        <xsl:when test="@read = 'cstring'">
          <set name="part_id" to="info"/><set name="value" to="pos(info)"/>
          <read part="info" kind="cstring" into="length"/>
        </xsl:when>
        <xsl:when test="@read = 'block'">
          <xsl:call-template name="read"><xsl:with-param name="op" select="@length"/><xsl:with-param name="into" select="'length'"/></xsl:call-template>
          <set name="part_id" to="info"/><set name="value" to="pos(info)"/><skip part="info" count="length"/>
        </xsl:when>
        <xsl:otherwise><xsl:call-template name="read"/></xsl:otherwise>
      </xsl:choose>
    </case>
  </xsl:template>
  <xsl:template name="read">
    <xsl:param name="op" select="@read"/><xsl:param name="into" select="'value'"/>
    <xsl:choose>
      <xsl:when test="$op = ('uleb','sleb')"><read part="info" kind="{$op}" into="{$into}"/></xsl:when>
      <xsl:otherwise>
        <read part="info" width="{if ($op = 'address-width') then 'addr_width' else if ($op = 'offset-width') then 'off_width' else $op}" into="{$into}"/>
      </xsl:otherwise>
    </xsl:choose>
  </xsl:template>
</xsl:stylesheet>
