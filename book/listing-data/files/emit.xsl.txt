<?xml version="1.0" encoding="UTF-8"?><xsl:stylesheet xmlns:xsl="http://www.w3.org/1999/XSL/Transform" xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:f="urn:sxml:workbook" xmlns:map="http://www.w3.org/2005/xpath-functions/map" version="4.0">
  <xsl:output method="text"/>
  <xsl:param name="optimize" as="xs:string" select="'yes'"/>
  <xsl:mode on-no-match="fail"/>
  <xsl:key name="cell" match="cell" use="@id"/>
  <xsl:function name="f:json" as="xs:string">
    <xsl:param name="value" as="item()"/>
    <xsl:sequence select="serialize($value, map {'method':'json'})"/>
  </xsl:function>

  <xsl:function name="f:row" as="xs:integer">
    <xsl:param name="address" as="xs:string"/>
    <xsl:sequence select="xs:integer(replace($address, '^[A-Z]+', ''))"/>
  </xsl:function>

  <xsl:function name="f:cell" as="xs:string">
    <xsl:param name="address" as="xs:string"/>
    <xsl:param name="row" as="xs:integer?"/>
    <xsl:variable name="offset" select="if ($row) then f:row($address) - $row else ()"/>
    <xsl:sequence select="'cells[' || (
      if ($offset = (0, -1)) then f:json(replace($address, '[0-9]+$', '')) ||
        (if ($offset = 0) then ' + row' else ' + (row - 1)')
      else f:json($address)
    ) || ']'"/>
  </xsl:function>

  <xsl:function name="f:metadata" as="xs:string">
    <xsl:param name="items" as="map(*)*"/>
    <xsl:sequence select="if ($optimize eq 'yes' and exists($items))
      then '[&#xA;  ' || string-join($items ! f:json(.), ',&#xA;  ') || ',&#xA;]'
      else f:json(array {$items})"/>
  </xsl:function>

  <xsl:function name="f:vertical-range" as="xs:boolean">
    <xsl:param name="range" as="element(range)"/>
    <xsl:variable name="reads" select="$range/read/@cell"/>
    <xsl:variable name="column" select="replace($reads[1], '[0-9]+$', '')"/>
    <xsl:sequence select="count($reads) ge 4 and (every $i in 1 to count($reads)
      satisfies $reads[$i] eq ($column || (f:row($reads[1]) + $i - 1)))"/>
  </xsl:function>

  <xsl:template match="/"><xsl:apply-templates select="program"/></xsl:template>

  <xsl:template match="/program">
    <xsl:variable name="input" select="interface/input"/>
    <xsl:variable name="schedule" select="interface/schedule"/>
    <xsl:variable name="outputs" select="interface/output"/>
    <xsl:text>// Generated from the workbook.
import { readInputs, round, pmt, sum, countPositive } from './runtime.js'
</xsl:text>
    <xsl:value-of select="'export const inputs = ' || f:metadata($input ! map {
      'key': string(@key), 'label': string(@label), 'minimum': xs:double(@minimum),
      'maximum': xs:double(@maximum), 'step': xs:double(@step),
      'defaultValue': xs:double(key('cell', @cell)/number)
    }) || '&#xA;'"/>
    <xsl:value-of select="'export const outputs = ' || f:metadata($outputs !
      map {'key': string(@key), 'label': string(@label)}) || '&#xA;'"/>
    <xsl:value-of select="'export const columns = ' || f:metadata($schedule/column !
      map {'key': string(@key), 'label': string(@label)}) || '&#xA;&#xA;'"/>
    <xsl:text>export function evaluateCells(values: unknown = {}): Record&lt;string, number&gt; {
  const args = readInputs(inputs, values)
  const cells: Record&lt;string, number&gt; = {}
</xsl:text>
    <xsl:if test="$optimize eq 'yes' and (some $range in cells//range satisfies f:vertical-range($range))">
      <xsl:text>  const columnValues = (column: string, first: number, last: number) =>
    Array.from({ length: last - first + 1 }, (_, i) => cells[column + (first + i)])
</xsl:text>
    </xsl:if>
    <xsl:choose>
      <xsl:when test="$optimize eq 'yes'">
        <xsl:call-template name="fold-rows">
          <xsl:with-param name="cells" select="cells/cell"/>
          <xsl:with-param name="inputs" select="$input"/>
        </xsl:call-template>
      </xsl:when>
      <xsl:otherwise>
        <xsl:call-template name="assignments">
          <xsl:with-param name="cells" select="cells/cell"/>
          <xsl:with-param name="inputs" select="$input"/>
        </xsl:call-template>
      </xsl:otherwise>
    </xsl:choose>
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

  <xsl:template name="fold-rows">
    <xsl:param name="cells" as="element(cell)*"/>
    <xsl:param name="inputs" as="element(input)*"/>
    <xsl:variable name="families" as="map(*)*">
      <xsl:call-template name="formula-families">
        <xsl:with-param name="cells" select="$cells[@formula or not(number)]"/>
      </xsl:call-template>
    </xsl:variable>
    <xsl:for-each select="$families">
      <xsl:value-of select="'  function ' || ?name || '(' ||
        (if (?relative) then 'row: number' else '') || ') {&#xA;    return ' ||
        ?body || '&#xA;  }&#xA;'"/>
    </xsl:for-each>
    <xsl:variable name="functions" select="map:merge(
      for $family in $families, $id in $family?ids return map:entry($id, $family))"/>
    <xsl:if test="exists($families)"><xsl:text>&#xA;</xsl:text></xsl:if>
    <xsl:variable name="rows" as="map(*)*">
      <xsl:for-each-group select="$cells" group-adjacent="f:row(@id)">
        <xsl:variable name="row" select="current-grouping-key()"/>
        <xsl:variable name="body">
          <xsl:call-template name="assignments">
            <xsl:with-param name="cells" select="current-group()"/>
            <xsl:with-param name="inputs" select="$inputs"/>
            <xsl:with-param name="row" tunnel="yes" select="$row"/>
            <xsl:with-param name="functions" select="$functions"/>
          </xsl:call-template>
        </xsl:variable>
        <xsl:sequence select="map {'row': $row, 'cells': current-group(), 'body': string($body)}"/>
      </xsl:for-each-group>
    </xsl:variable>
    <!-- The row minus its position stays constant only across consecutive rows. -->
    <xsl:for-each-group select="$rows" group-adjacent="(?row - position()) || ':' || ?body">
      <xsl:variable name="run" select="current-group()"/>
      <xsl:choose>
        <xsl:when test="count($run) ge 3">
          <xsl:value-of select="'  for (let row = ' || ?row || '; row &lt;= ' ||
            $run[last()]?row || '; row += 1) {&#xA;'"/>
          <xsl:value-of select="?body"/>
          <xsl:text>  }
</xsl:text>
        </xsl:when>
        <xsl:otherwise>
          <xsl:call-template name="assignments">
            <xsl:with-param name="cells" select="$run?cells"/>
            <xsl:with-param name="inputs" select="$inputs"/>
            <xsl:with-param name="functions" select="$functions"/>
          </xsl:call-template>
        </xsl:otherwise>
      </xsl:choose>
    </xsl:for-each-group>
  </xsl:template>

  <xsl:template name="formula-families" as="map(*)*">
    <xsl:param name="cells" as="element(cell)*"/>
    <xsl:variable name="formulas" as="map(*)*">
      <xsl:for-each select="$cells">
        <xsl:variable name="row" select="f:row(@id)"/>
        <xsl:variable name="reads" select=".//read[not(parent::range)] |
          .//range[not(f:vertical-range(.))]/read"/>
        <xsl:variable name="relative" select="some $read in $reads satisfies
          f:row($read/@cell) - $row = (0, -1)"/>
        <xsl:variable name="body">
          <xsl:apply-templates select="*">
            <xsl:with-param name="row" tunnel="yes" select="if ($relative) then $row else ()"/>
            <xsl:with-param name="indent" tunnel="yes" select="'    '"/>
          </xsl:apply-templates>
        </xsl:variable>
        <xsl:sequence select="map {'cell': ., 'relative': $relative, 'body': string($body)}"/>
      </xsl:for-each>
    </xsl:variable>
    <xsl:for-each-group select="$formulas" group-by="?relative || ':' || ?body">
      <xsl:variable name="relative" select="?relative and count(current-group()) gt 1"/>
      <xsl:variable name="body">
        <xsl:choose>
          <xsl:when test="?relative and not($relative)">
            <xsl:apply-templates select="?cell/*">
              <xsl:with-param name="indent" tunnel="yes" select="'    '"/>
            </xsl:apply-templates>
          </xsl:when>
          <xsl:otherwise><xsl:value-of select="?body"/></xsl:otherwise>
        </xsl:choose>
      </xsl:variable>
      <xsl:sequence select="map {'name': 'formula' || ?cell/@id,
        'ids': current-group()?cell/@id ! string(), 'relative': $relative, 'body': string($body)}"/>
    </xsl:for-each-group>
  </xsl:template>

  <xsl:template name="assignments">
    <xsl:param name="cells" as="element(cell)*"/>
    <xsl:param name="inputs" as="element(input)*"/>
    <xsl:param name="functions" as="map(*)" select="map {}"/>
    <xsl:param name="row" as="xs:integer?" tunnel="yes" select="()"/>
    <xsl:variable name="indent" select="if ($row) then '    ' else '  '"/>
    <xsl:for-each select="$cells">
      <xsl:variable name="id" select="string(@id)"/>
      <xsl:variable name="binding" select="$inputs[@cell = $id]"/>
      <xsl:variable name="function" select="$functions($id)"/>
      <xsl:value-of select="$indent || f:cell($id, $row) || ' = '"/>
      <xsl:choose>
        <xsl:when test="$binding"><xsl:value-of select="'args[' || f:json(string($binding/@key)) || ']'"/></xsl:when>
        <xsl:when test="exists($function)">
          <xsl:value-of select="$function?name || '(' ||
            (if ($function?relative) then if ($row) then 'row' else string(f:row($id)) else '') || ')'"/>
        </xsl:when>
        <xsl:otherwise>
          <xsl:apply-templates select="*">
            <xsl:with-param name="indent" tunnel="yes" select="$indent"/>
          </xsl:apply-templates>
        </xsl:otherwise>
      </xsl:choose>
      <xsl:text>&#xA;</xsl:text>
    </xsl:for-each>
  </xsl:template>

  <xsl:template match="number">
    <xsl:param name="row" as="xs:integer?" tunnel="yes" select="()"/>
    <xsl:variable name="offset" select="if ($row and parent::cell and . castable as xs:integer and
      xs:integer(.) ge 1 and xs:integer(.) le 1048576) then xs:integer(.) - $row else ()"/>
    <xsl:value-of select="if (empty($offset)) then string(.) else if ($offset = 0) then 'row'
      else if ($offset lt 0) then 'row - ' || abs($offset) else 'row + ' || $offset"/>
  </xsl:template>
  <xsl:template match="string"><xsl:value-of select="f:json(string(.))"/></xsl:template>
  <xsl:template match="read">
    <xsl:param name="row" as="xs:integer?" tunnel="yes" select="()"/>
    <xsl:value-of select="f:cell(@cell, $row)"/>
  </xsl:template>
  <xsl:template match="range">
    <xsl:choose>
      <xsl:when test="$optimize eq 'yes' and f:vertical-range(.)">
        <xsl:variable name="first" select="read[1]/@cell"/>
        <xsl:value-of select="'columnValues(' || f:json(replace($first, '[0-9]+$', '')) || ', ' ||
          f:row($first) || ', ' || f:row(read[last()]/@cell) || ')'"/>
      </xsl:when>
      <xsl:otherwise>
        <xsl:text>[</xsl:text>
        <xsl:for-each select="read">
          <xsl:if test="position() gt 1"><xsl:text>, </xsl:text></xsl:if>
          <xsl:apply-templates select="."/>
        </xsl:for-each>
        <xsl:text>]</xsl:text>
      </xsl:otherwise>
    </xsl:choose>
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
    <xsl:param name="indent" as="xs:string" tunnel="yes" select="''"/>
    <xsl:variable name="branch-indent" select="$indent || '  '"/>
    <xsl:variable name="gap" select="if ($optimize eq 'yes') then '&#xA;' || $branch-indent else ' '"/>
    <xsl:text>(</xsl:text><xsl:apply-templates select="*[1]"/>
    <xsl:value-of select="$gap || '? '"/>
    <xsl:apply-templates select="*[2]">
      <xsl:with-param name="indent" tunnel="yes" select="$branch-indent"/>
    </xsl:apply-templates>
    <xsl:value-of select="$gap || ': '"/>
    <xsl:apply-templates select="*[3]">
      <xsl:with-param name="indent" tunnel="yes" select="$branch-indent"/>
    </xsl:apply-templates>
    <xsl:text>)</xsl:text>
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
