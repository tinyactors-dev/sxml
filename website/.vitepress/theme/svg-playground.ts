import runs from '../../playground/kubernetes-ci-runs.json' with { type: 'json' }

export const pointsXml = `<runs>${runs.slice(0, 6).map(run => `
  <point time="${run.finished.slice(11, 16)}" failures="${run.failed}"/>`).join('')}
</runs>`

export const svgQuery = `declare default element namespace "http://www.w3.org/2000/svg";

let $data := /*:runs/*:point
let $max := max((1, $data/@failures ! xs:decimal(.)))
let $step := 492 div max((1, count($data) - 1))
return <svg viewBox="0 0 640 248" font-family="system-ui, sans-serif">
  <title>Failed tests over six Kubernetes CI runs</title>
  <rect width="640" height="248" rx="12" fill="#172925"/>
  <text x="38" y="38" font-size="23" fill="#fff9e9">Failed tests per run</text>
  <path d="M72 71H600 M72 178H600" stroke="#52736b" stroke-dasharray="3 4"/>
  <g fill="#a8cec4" font-size="13" text-anchor="end">
    <text x="63" y="75">{$max}</text>
    <text x="63" y="182">0</text>
  </g>
  {
    for $point at $i in $data
    let $x := 88 + ($i - 1) * $step
    let $value := xs:decimal($point/@failures)
    let $y := 178 - 107 * $value div $max
    let $ink := if ($value > 0) then "#ffb677" else "#89cfbd"
    return <g>
      <line x1="{$x}" y1="178" x2="{$x}" y2="{$y}" stroke="{$ink}" stroke-width="3"/>
      <circle cx="{$x}" cy="{$y}" r="6" fill="{$ink}"/>
      <text x="{$x}" y="207" fill="#e2eadf" font-size="13" text-anchor="middle">{$point/@time/string()}</text>
    </g>
  }
  <text x="334" y="230" fill="#a8cec4" font-size="12" text-anchor="middle">Run finished (UTC)</text>
</svg>`

export const svgStylesheet = `<xsl:stylesheet version="3.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns="http://www.w3.org/2000/svg" exclude-result-prefixes="xs">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:template match="/runs">
    <xsl:variable name="max" select="max((1, point/@failures ! xs:decimal(.)))"/>
    <xsl:variable name="step" select="492 div max((1, count(point) - 1))"/>
    <svg viewBox="0 0 640 248" font-family="system-ui, sans-serif">
      <title>Failed tests over six Kubernetes CI runs</title>
      <rect width="640" height="248" rx="12" fill="#172925"/>
      <text x="38" y="38" font-size="23" fill="#fff9e9">Failed tests per run</text>
      <path d="M72 71H600 M72 178H600" stroke="#52736b" stroke-dasharray="3 4"/>
      <g fill="#a8cec4" font-size="13" text-anchor="end">
        <text x="63" y="75"><xsl:value-of select="$max"/></text>
        <text x="63" y="182">0</text>
      </g>
      <xsl:for-each select="point">
        <xsl:variable name="x" select="88 + (position() - 1) * $step"/>
        <xsl:variable name="value" select="xs:decimal(@failures)"/>
        <xsl:variable name="y" select="178 - 107 * $value div $max"/>
        <xsl:variable name="ink" select="if ($value > 0) then '#ffb677' else '#89cfbd'"/>
        <g>
          <line x1="{$x}" y1="178" x2="{$x}" y2="{$y}" stroke="{$ink}" stroke-width="3"/>
          <circle cx="{$x}" cy="{$y}" r="6" fill="{$ink}"/>
          <text x="{$x}" y="207" fill="#e2eadf" font-size="13" text-anchor="middle"><xsl:value-of select="@time"/></text>
        </g>
      </xsl:for-each>
      <text x="334" y="230" fill="#a8cec4" font-size="12" text-anchor="middle">Run finished (UTC)</text>
    </svg>
  </xsl:template>
</xsl:stylesheet>`
