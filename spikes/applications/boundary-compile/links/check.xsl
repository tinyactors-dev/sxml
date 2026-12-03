<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="xml" indent="yes" omit-xml-declaration="yes"/>
  <xsl:template match="/package">
    <resource interface="api" name="checker">
      <set name="pages" type="string"/>
      <constructor><for each="page-keys" as="key"><add set="pages" key="key"/></for></constructor>
      <method name="check-page">
        <for each="links" as="link">
          <if test="absent" set="pages" key="link.target">
            <emit>
              <field name="source" from="source"/>
              <xsl:for-each select="interface[@name='api']/record[@name='link']/field">
                <field name="{@name}" from="link.{@name}"/>
              </xsl:for-each>
            </emit>
          </if>
        </for>
      </method>
    </resource>
  </xsl:template>
</xsl:stylesheet>
