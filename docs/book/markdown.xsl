<?xml version="1.0" encoding="UTF-8"?><xsl:stylesheet xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema" version="4.0">
  <xsl:output method="text"/>
  <xsl:param name="page" as="xs:string" required="yes"/>
  <xsl:mode on-no-match="shallow-skip"/>
  <xsl:mode name="inline" on-no-match="text-only-copy"/>
  <xsl:variable name="lf" select="codepoints-to-string(10)"/>

  <xsl:template match="/book">
    <xsl:choose>
      <xsl:when test="$page = 'sidebar'">
        <xsl:value-of select="serialize(array {
          map {'text': string(@title), 'link': '/book/'},
          chapter[not(@id = 'index' or @appendix = 'true')] ! map {'text': string(@title), 'link': '/book/' || @id},
          part ! map {'text': string(@title), 'items': array {
            chapter ! map {'text': string(@title), 'link': '/book/' || @id}
          }},
          chapter[listings] ! map {'text': string(@title), 'link': '/book/' || @id}
        }, map {'method': 'json', 'indent': true()})"/>
      </xsl:when>
      <xsl:otherwise>
        <xsl:variable name="chapter" select=".//chapter[@id = $page]"/>
        <xsl:if test="count($chapter) ne 1">
          <xsl:message terminate="yes" select="'Expected one chapter for ' || $page"/>
        </xsl:if>
        <xsl:if test="$chapter/listings"><xsl:text>---
aside: true
outline: false
sourceListings: true
---

</xsl:text></xsl:if>
        <xsl:text>&lt;!-- Generated from docs/book/book.xml. --&gt;

</xsl:text>
        <xsl:value-of select="'# ' || $chapter/@title || $lf || $lf"/>
        <xsl:if test="$chapter/@stage = 'outline'">
          <xsl:text>&gt; Chapter outline

</xsl:text>
        </xsl:if>
        <xsl:apply-templates select="$chapter/*"/>
      </xsl:otherwise>
    </xsl:choose>
  </xsl:template>

  <xsl:template match="section">
    <xsl:value-of select="'## ' || @title || $lf || $lf"/>
    <xsl:apply-templates select="*"/>
  </xsl:template>

  <xsl:template match="figure">
    <xsl:value-of select="'![' || @alt || '](' || @src || ')' || $lf || $lf"/>
  </xsl:template>

  <xsl:template match="figure[@file]">
    <xsl:variable name="svg" select="unparsed-text(resolve-uri(@file, base-uri(.)))"/>
    <xsl:value-of select="'&lt;div&gt;' || $lf || replace($svg, '\n\s*\n', $lf) ||
      '&lt;/div&gt;' || $lf || $lf"/>
  </xsl:template>

  <xsl:template match="p">
    <xsl:apply-templates select="node()" mode="inline"/>
    <xsl:value-of select="$lf || $lf"/>
  </xsl:template>

  <xsl:template match="code" mode="inline">
    <xsl:value-of select="'`' || . || '`'"/>
  </xsl:template>

  <xsl:template match="em" mode="inline">
    <xsl:text>*</xsl:text><xsl:apply-templates mode="inline"/><xsl:text>*</xsl:text>
  </xsl:template>

  <xsl:template match="link" mode="inline">
    <xsl:value-of select="'[' || . || '](' || @href || ')'"/>
    <!-- Standalone HTML links need a native document navigation. -->
    <xsl:if test="matches(@href, '^/book/assets/[^?#]+\.html([?#]|$)')">
      <xsl:text>{target=_self}</xsl:text>
    </xsl:if>
  </xsl:template>

  <xsl:template match="listing">
    <xsl:value-of select="'```' || @language || $lf || replace(string(.), '^\n|\n$', '') || $lf || '```' || $lf || $lf"/>
  </xsl:template>

  <xsl:template match="exercise">
    <xsl:variable name="program" select="replace(string(program), '^\n|\n$', '')"/>
    <xsl:if test="program">
      <xsl:variable name="lang" select="if (@engine = ('xpath', 'xquery')) then @engine
        else if (@engine = 'mcp') then 'json' else 'xml'"/>
      <xsl:value-of select="'```' || $lang || $lf || $program || $lf || '```' || $lf || $lf"/>
    </xsl:if>
    <xsl:variable name="config" select="map:merge((
      map {'engine': string(@engine), 'program': $program},
      @*[not(local-name() = ('engine', 'resources'))] ! map:entry(local-name(), string(.)),
      if (@resources) then map {'resources': array {tokenize(@resources, '\s+')}} else (),
      if (variable) then map {'variables': map:merge(variable ! map:entry(string(@name), string(.)))} else ()
    ))" xmlns:map="http://www.w3.org/2005/xpath-functions/map"/>
    <xsl:variable name="json" select="serialize($config, map {'method': 'json'})"/>
    <xsl:value-of select="'&lt;BookExercise :config=&quot;' ||
      replace(replace(replace($json, '&amp;', '&amp;amp;'), '&lt;', '&amp;lt;'), '&quot;', '&amp;quot;') ||
      '&quot; /&gt;' || $lf || $lf"/>
    <xsl:apply-templates select="terminal"/>
  </xsl:template>

  <xsl:template match="terminal">
    <xsl:value-of select="'::: details Run in a terminal' || $lf || $lf || '```sh' || $lf ||
      replace(string(.), '^\n|\n$', '') || $lf || '```' || $lf || $lf || ':::' || $lf || $lf"/>
  </xsl:template>

  <xsl:template match="example">
    <xsl:value-of select="'```' || @language || $lf || unparsed-text(resolve-uri(@file, base-uri(.))) || '```' || $lf || $lf"/>
    <xsl:if test="starts-with(@file, 'workbook/')">
      <xsl:variable name="path" select="substring-after(@file, 'workbook/')"/>
      <xsl:value-of select="'[Open `' || $path || '` in Source listings](/book/listings?file=' ||
        encode-for-uri($path) || ')' || $lf || $lf"/>
    </xsl:if>
  </xsl:template>

  <xsl:template match="list">
    <xsl:for-each select="item">
      <xsl:text>- </xsl:text><xsl:apply-templates mode="inline"/><xsl:value-of select="$lf"/>
    </xsl:for-each>
    <xsl:value-of select="$lf"/>
  </xsl:template>

  <xsl:template match="table">
    <xsl:for-each select="thead/tr | tbody/tr">
      <xsl:text>|</xsl:text>
      <xsl:for-each select="*">
        <xsl:text> </xsl:text>
        <xsl:apply-templates select="node()" mode="inline"/>
        <xsl:text> |</xsl:text>
      </xsl:for-each>
      <xsl:value-of select="$lf"/>
      <xsl:if test="parent::thead">
        <xsl:value-of select="'|' || string-join(* ! ' --- |', '') || $lf"/>
      </xsl:if>
    </xsl:for-each>
    <xsl:value-of select="$lf"/>
  </xsl:template>

  <xsl:template match="source" mode="inline">
    <xsl:value-of select="'[`' || . || '`](/book/listings?file=' || encode-for-uri(@path) || ')'"/>
  </xsl:template>

  <xsl:template match="listings">
    <xsl:value-of select="'&lt;SourceListings /&gt;' || $lf"/>
  </xsl:template>

  <xsl:template match="spreadsheet-diagram">
    <xsl:variable name="rows" select="array {
      *:worksheet/*:sheetData/*:row ! map {
        'number': string(@r),
        'cells': array { *:c ! map {
          'address': string(@r), 'value': string(*:v), 'formula': string(*:f)
        }}
      }
    }"/>
    <xsl:variable name="json" select="serialize($rows, map {'method': 'json'})"/>
    <xsl:value-of select="'&lt;SpreadsheetDiagram :rows=&quot;' ||
      replace(replace(replace($json, '&amp;', '&amp;amp;'), '&lt;', '&amp;lt;'), '&quot;', '&amp;quot;') ||
      '&quot; /&gt;' || $lf || $lf"/>
  </xsl:template>

  <xsl:template match="worksheet"><xsl:text>&lt;Worksheet</xsl:text><xsl:if test="@formulas = 'true'"><xsl:text> formula-view</xsl:text></xsl:if><xsl:text> /&gt;

</xsl:text></xsl:template>

  <xsl:template match="contents"><xsl:for-each select="/book/chapter[not(@id = 'index' or @appendix = 'true')]"><xsl:value-of select="'[' || @title || '](/book/' || @id || ')' || $lf || $lf"/></xsl:for-each>
    <xsl:for-each select="/book/part">
      <xsl:value-of select="'## ' || @title || $lf || $lf"/>
      <xsl:for-each select="chapter">
        <xsl:value-of select="'- [' || @title || '](/book/' || @id || ')' || $lf"/>
      </xsl:for-each>
      <xsl:value-of select="$lf"/>
    </xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
