export const palettes = [
  { name: 'Sundown', ink: '#160f2d', first: '#ffb343', second: '#f44192', third: '#a171ff' },
  { name: 'Lagoon', ink: '#082a31', first: '#ceff8d', second: '#3bd6cc', third: '#558dff' },
  { name: 'Riso', ink: '#f8ead1', first: '#eb452c', second: '#28349c', third: '#f4a621' },
] as const

export function artInput(count: number, phase: number, palette: typeof palettes[number]) {
  const { ink, first, second, third } = palette
  return `<art count="${count}" phase="${phase}">
  <palette ink="${ink}" first="${first}" second="${second}" third="${third}"/>
</art>`
}

const header = `declare default element namespace "http://www.w3.org/2000/svg";
`
const input = `let $art := /*:art
let $p := $art/*:palette
let $count := max((1, min((96, xs:integer($art/@count)))))
let $phase := xs:integer($art/@phase)
`

const rosette = header + `
(: Define a petal once, then stamp it using rotations and a palette. :)
declare function local:petal($angle, $color) {
  <use href="#petal" transform="rotate({$angle})"
       stroke="{$color}" fill="{$color}" fill-opacity=".09"/>
};

` + input + `return
<svg viewBox="0 0 720 460">
  <title>Petal press</title>
  <defs>
    <path id="petal" d="M0 0 C-138 -54 -76 -198 0 -196 C76 -198 138 -54 0 0Z"/>
    <radialGradient id="halo">
      <stop stop-color="{$p/@third}" stop-opacity=".26"/>
      <stop offset="1" stop-color="{$p/@ink}" stop-opacity="0"/>
    </radialGradient>
  </defs>
  <rect width="720" height="460" fill="{$p/@ink}"/>
  <ellipse cx="360" cy="230" rx="306" ry="225" fill="url(#halo)"/>
  <g transform="translate(360 230)" stroke-width="1.25">
    <g fill="none" stroke="{$p/@first}" stroke-opacity=".35">
      <circle r="213"/><circle r="205" stroke-dasharray="1 9"/>
    </g>
    {
      let $colors := ($p/@first, $p/@second, $p/@third)
      return for $i in 0 to ($count - 1)
      return local:petal($phase + 360 * $i div $count, $colors[$i mod 3 + 1])
    }
    <circle r="6" fill="{$p/@first}"/>
  </g>
</svg>`

const contours = header + `
(: Sample a wave across the canvas, then turn the samples into a path. :)
declare function local:wave($row, $phase) {
  string-join(
    for $i in 0 to 90
    let $x := $i * 8
    let $t := $i div 15 + $row div 11 + $phase div 20
    let $y := 65 + $row * 8 + 37 * math:sin($t) + 22 * math:cos($t * 1.7)
    return (if ($i = 0) then "M" else "L") || $x || "," || round($y, 2),
    " "
  )
};

` + input + `return
<svg viewBox="0 0 720 460">
  <title>Signal tide</title>
  <defs>
    <linearGradient id="current" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop stop-color="{$p/@first}"/>
      <stop offset=".5" stop-color="{$p/@second}"/>
      <stop offset="1" stop-color="{$p/@third}"/>
    </linearGradient>
  </defs>
  <rect width="720" height="460" fill="{$p/@ink}"/>
  <circle cx="{500 + $phase mod 140}" cy="122" r="52" fill="{$p/@first}" opacity=".72"/>
  <g stroke="url(#current)" fill="none">
    {
      for $i in 0 to ($count - 1)
      return <path d="{local:wave($i, $phase)}" stroke-width="{if ($i mod 5 = 0) then 2 else .8}"
                   opacity="{if ($i mod 5 = 0) then .95 else .5}"/>
    }
  </g>
</svg>`

const quilt = `<xsl:stylesheet version="3.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns="http://www.w3.org/2000/svg" exclude-result-prefixes="xs">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:template match="/art">
    <xsl:variable name="count" select="max((1, min((48, xs:integer(@count)))))"/>
    <xsl:variable name="phase" select="xs:integer(@phase)"/>
    <xsl:variable name="in" select="."/>
    <svg viewBox="0 0 720 460">
      <title>Patchwork</title>
      <rect width="720" height="460" fill="{palette/@ink}"/>
      <xsl:for-each select="1 to $count">
        <xsl:variable name="i" select=". - 1"/>
        <xsl:call-template name="tile">
          <xsl:with-param name="x" select="120 + ($i mod 8) * 60"/>
          <xsl:with-param name="y" select="50 + ($i idiv 8) * 60"/>
          <xsl:with-param name="turn" select="($i * 13 + $i idiv 8 + $phase idiv 12) mod 4"/>
          <xsl:with-param name="colors" select="$in/palette/(@first, @second, @third)"/>
        </xsl:call-template>
      </xsl:for-each>
    </svg>
  </xsl:template>
  <xsl:template name="tile">
    <xsl:param name="x"/><xsl:param name="y"/>
    <xsl:param name="turn"/><xsl:param name="colors"/>
    <g transform="translate({$x} {$y})">
      <rect width="59" height="59" fill="{$colors[$turn mod 3 + 1]}"/>
      <g transform="rotate({90 * $turn} 29.5 29.5)">
        <path d="M0 59 A59 59 0 0 1 59 0 V59Z" fill="{$colors[($turn + 1) mod 3 + 1]}"/>
        <circle cx="45" cy="45" r="7" fill="{$colors[($turn + 2) mod 3 + 1]}"/>
      </g>
    </g>
  </xsl:template>
</xsl:stylesheet>`

const fireflies = header + `
declare function local:fly($i, $phase, $p) {
  let $angle := $i * 2.39996323 + $phase div 22
  let $radius := 12 * math:sqrt($i)
  let $x := 360 + 2.3 * $radius * math:cos($angle)
  let $y := 230 + 1.55 * $radius * math:sin($angle)
  let $colors := ($p/@first, $p/@second, $p/@third)
  return <g class="fly" role="button" tabindex="0" aria-label="Firefly {$i}" aria-pressed="false"
            transform="translate({$x} {$y})" fill="{$colors[$i mod 3 + 1]}">
    <circle r="15" fill="transparent"/>
    <circle class="glow" r="34" fill="transparent" pointer-events="none"/>
    <circle class="spark" r="{3 + $i mod 4}" pointer-events="none"/>
  </g>
};

` + input + `return
<svg viewBox="0 0 720 460">
  <title>Firefly garden</title>
  <style>
    .fly {{ cursor: pointer; }}
    .fly:focus-visible {{ outline: none; }}
    .fly:focus-visible .spark {{ stroke: white; stroke-width: 2; }}
    .fly .spark {{ transition: r .25s; }}
    .fly.lit .spark {{ r: 12; }}
    .fly.lit .glow {{ fill: inherit; opacity: .23; }}
  </style>
  <rect width="720" height="460" fill="{$p/@ink}"/>
  <g stroke="{$p/@third}" fill="none" opacity=".21">
    <ellipse cx="360" cy="230" rx="306" ry="198"/>
    <ellipse cx="360" cy="230" rx="246" ry="164" stroke-dasharray="1 8"/>
  </g>
  {for $i in 1 to $count return local:fly($i, $phase, $p)}
  <script><![CDATA[
    document.querySelectorAll('.fly').forEach(fly => {
      function toggle() {
        const lit = fly.classList.toggle('lit');
        fly.setAttribute('aria-pressed', String(lit));
      }
      fly.addEventListener('click', toggle);
      fly.addEventListener('keydown', event => {
        if (['Enter', ' '].includes(event.key)) {
          event.preventDefault();
          toggle();
        }
      });
    });
  ]]></script>
</svg>`

export const artworks = [
  { name: 'Petal press', engine: 'xquery', program: rosette, count: 32, amounts: [12, 32, 60], control: 'Petals', palette: 0,
    hint: 'Stamp one path around a circle. Change the petal count, then find local:petal() in the query.' },
  { name: 'Signal tide', engine: 'xquery', program: contours, count: 40, amounts: [16, 28, 40], control: 'Lines', palette: 1,
    hint: 'Sample sine and cosine to draw each contour. Shift the phase to move the waves.' },
  { name: 'Patchwork', engine: 'xslt', program: quilt, count: 48, amounts: [16, 32, 48], control: 'Tiles', palette: 2,
    hint: 'Make a quilt from a named XSLT template. Shift the phase to rotate the tiles.' },
  { name: 'Firefly garden', engine: 'xquery', program: fireflies, count: 40, amounts: [14, 26, 40], control: 'Fireflies', palette: 0,
    hint: 'Grow a spiral with XQuery. Enable SVG scripts, then tap a firefly or use Tab and Enter to make it glow.' },
] as const
