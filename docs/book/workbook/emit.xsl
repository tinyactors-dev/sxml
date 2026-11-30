<?xml version="1.0" encoding="UTF-8"?><xsl:stylesheet xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:f="urn:sxml:workbook" version="4.0">
  <xsl:output method="text"/>
  <xsl:mode on-no-match="fail"/>
  <xsl:key name="cell" match="cell" use="@id"/>
  <xsl:function name="f:json" as="xs:string">
    <xsl:param name="value" as="item()"/>
    <xsl:sequence select="serialize($value, map {'method':'json'})"/>
  </xsl:function>

  <xsl:template match="/"><xsl:apply-templates select="program"/></xsl:template>

  <xsl:template match="/program">
    <xsl:variable name="input" select="interface/input"/>
    <xsl:variable name="schedule" select="interface/schedule"/>
    <xsl:variable name="outputs" select="interface/output"/>
    <xsl:text>// Generated from the workbook.
import { readInputs, round, pmt, sum, countPositive } from './runtime.js'
</xsl:text>
    <xsl:value-of select="'export const inputs = ' || f:json(array {       $input ! map {'key': string(@key), 'label': string(@label), 'minimum': xs:double(@minimum),         'maximum': xs:double(@maximum), 'step': xs:double(@step),         'defaultValue': xs:double(key('cell', @cell)/number)}     }) || '&#xA;'"/>
    <xsl:value-of select="'export const outputs = ' || f:json(array {       $outputs ! map {'key': string(@key), 'label': string(@label)}     }) || '&#xA;'"/>
    <xsl:value-of select="'export const columns = ' || f:json(array {       $schedule/column ! map {'key': string(@key), 'label': string(@label)}     }) || '&#xA;&#xA;'"/>
    <xsl:text>export function evaluateCells(values: unknown = {}): Record&lt;string, number&gt; {
  const args = readInputs(inputs, values)
  const cells: Record&lt;string, number&gt; = {}
</xsl:text>
    <xsl:for-each select="cells/cell">
      <xsl:variable name="id" select="string(@id)"/>
      <xsl:variable name="binding" select="$input[@cell = $id]"/>
      <xsl:value-of select="'  cells[' || f:json($id) || '] = '"/>
      <xsl:choose>
        <xsl:when test="$binding"><xsl:value-of select="'args[' || f:json(string($binding/@key)) || ']'"/></xsl:when>
        <xsl:otherwise><xsl:apply-templates select="*"/></xsl:otherwise>
      </xsl:choose>
      <xsl:text>
</xsl:text>
    </xsl:for-each>
    <xsl:text>  return cells
}

</xsl:text>
    <xsl:text>export function calculate(values: unknown = {}) {
  const cells = evaluateCells(values)
  const summary = {
</xsl:text>
    <xsl:for-each select="$outputs">
      <xsl:value-of select="'    ' || f:json(string(@key)) || ': cells[' || f:json(string(@cell)) || '],&#xA;'"/>
    </xsl:for-each>
    <xsl:text>  }
  const schedule: Record&lt;string, number&gt;[] = []
</xsl:text>
    <xsl:value-of select="'  for (let row = ' || xs:integer($schedule/@start) || '; row &lt;= ' ||       xs:integer($schedule/@end) || '; row += 1) {&#xA;'"/>
    <xsl:text>    if (schedule.length &gt;= summary.payoffMonth) break
    schedule.push({
</xsl:text>
    <xsl:for-each select="$schedule/column">
      <xsl:value-of select="'      ' || f:json(string(@key)) || ': cells[' || f:json(string(@letter)) || ' + row],&#xA;'"/>
    </xsl:for-each>
    <xsl:text>    })
  }
  return { summary, schedule }
}
</xsl:text>
  </xsl:template>

  <xsl:template match="number"><xsl:value-of select="."/></xsl:template>
  <xsl:template match="string"><xsl:value-of select="f:json(string(.))"/></xsl:template>
  <xsl:template match="read"><xsl:value-of select="'cells[' || f:json(string(@cell)) || ']'"/></xsl:template>
  <xsl:template match="range">
    <xsl:text>[</xsl:text><xsl:apply-templates select="read"/><xsl:text>]</xsl:text>
  </xsl:template>
  <xsl:template match="range/read[position() gt 1]">
    <xsl:text>, </xsl:text><xsl:value-of select="'cells[' || f:json(string(@cell)) || ']'"/>
  </xsl:template>
  <xsl:template match="unary">
    <xsl:value-of select="'(' || @op"/><xsl:apply-templates select="*"/><xsl:text>)</xsl:text>
  </xsl:template>
  <xsl:template match="binary">
    <xsl:text>(</xsl:text><xsl:apply-templates select="*[1]"/>
    <xsl:value-of select="' ' || (if (@op = '=') then '===' else if (@op = '&lt;>') then '!==' else string(@op)) || ' '"/>
    <xsl:apply-templates select="*[2]"/><xsl:text>)</xsl:text>
  </xsl:template>

  <xsl:template match="call[@name='IF']">
    <xsl:text>(</xsl:text><xsl:apply-templates select="*[1]"/><xsl:text> ? </xsl:text>
    <xsl:apply-templates select="*[2]"/><xsl:text> : </xsl:text>
    <xsl:apply-templates select="*[3]"/><xsl:text>)</xsl:text>
  </xsl:template>
  <xsl:template match="call[@name='COUNTIF']">
    <xsl:text>countPositive(</xsl:text><xsl:apply-templates select="*[1]"/><xsl:text>)</xsl:text>
  </xsl:template>
  <xsl:template match="call">
    <xsl:variable name="name" select="lower-case(@name)"/>
    <xsl:value-of select="(if ($name = ('min', 'max')) then 'Math.' else '') || $name || '('"/>
    <xsl:for-each select="*">
      <xsl:if test="position() gt 1"><xsl:text>, </xsl:text></xsl:if>
      <xsl:apply-templates select="."/>
    </xsl:for-each>
    <xsl:text>)</xsl:text>
  </xsl:template>
</xsl:stylesheet>
