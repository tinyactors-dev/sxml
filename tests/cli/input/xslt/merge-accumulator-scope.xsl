<xsl:stylesheet xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:err="http://www.w3.org/2005/xqt-errors" version="4.0" exclude-result-prefixes="#all">
  <xsl:accumulator name="left" initial-value="1">
    <xsl:accumulator-rule match="book" select="$value"/>
  </xsl:accumulator>
  <xsl:accumulator name="right" initial-value="2">
    <xsl:accumulator-rule match="book" select="$value"/>
  </xsl:accumulator>
  <xsl:template match="/">
    <result>
      <xsl:merge>
        <xsl:merge-source name="left" for-each-source="'../books.xml'" use-accumulators="left" select="catalog/book[1]">
          <xsl:merge-key select="1"/>
        </xsl:merge-source>
        <xsl:merge-source name="right" for-each-source="'../books.xml'" use-accumulators="right" select="catalog/book[1]">
          <xsl:merge-key select="1"/>
        </xsl:merge-source>
        <xsl:merge-action>
          <xsl:value-of select="current-merge-group('left') ! accumulator-after('left')"/>
          <xsl:value-of select="current-merge-group('right') ! accumulator-after('right')"/>
          <xsl:try>
            <xsl:value-of select="current-merge-group('right') ! accumulator-after('left')"/>
            <xsl:catch errors="err:XTDE3362">
              <isolated/>
            </xsl:catch>
          </xsl:try>
        </xsl:merge-action>
      </xsl:merge>
    </result>
  </xsl:template>
</xsl:stylesheet>