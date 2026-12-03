<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text" encoding="UTF-8"/>
  <xsl:mode on-no-match="fail"/>
  <xsl:strip-space elements="*"/>

  <xsl:template match="/">
    <xsl:apply-templates select="word-loop"/>
  </xsl:template>

  <xsl:template match="word-loop">
    <xsl:apply-templates select="number"/>
    <xsl:text>
function diagnostic(code, word, offset) {
  return { kind: "diagnostic", code, word, offset };
}

// words is an array of Uint8Array views containing contract-valid UTF-8 words.
export function </xsl:text><xsl:value-of select="@export"/><xsl:text>(words) {
  let verbose = false;
  let jobs = </xsl:text><xsl:value-of select="@default"/><xsl:text>;
</xsl:text><xsl:if test="@jobs-update = 'first'"><xsl:text>  let seenJobs = false;
</xsl:text></xsl:if><xsl:text>  const files = new Uint32Array(words.length);
  let count = 0;
  for (let i = 0; i &lt; words.length; i++) {
    let w = words[i];
    let offset;
</xsl:text>
    <xsl:apply-templates select="case"/>
    <xsl:text> else {
</xsl:text>
    <xsl:apply-templates select="reject-unknown | append-word"/>
    <xsl:text>    }

    const value = readDecimal(w, offset);
    if (value === -1) return diagnostic("jobs-syntax", i + 1, offset);
    if (value === -2) return diagnostic("jobs-range", i + 1, offset);
</xsl:text>
    <xsl:choose>
      <xsl:when test="@jobs-update = 'last'"><xsl:text>    jobs = value;
</xsl:text></xsl:when>
      <xsl:when test="@jobs-update = 'first'"><xsl:text>    if (!seenJobs) {
      jobs = value;
      seenJobs = true;
    }
</xsl:text></xsl:when>
      <xsl:otherwise><xsl:message terminate="yes">Unknown jobs update</xsl:message></xsl:otherwise>
    </xsl:choose>
    <xsl:text>  }
  return { kind: "options", verbose, jobs, files: files.subarray(0, count) };
}
</xsl:text>
  </xsl:template>

  <xsl:template match="number">
    <xsl:text>function readDecimal(w, start) {
  const size = w.length - start;
</xsl:text>
    <xsl:text expand-text="yes">  if (size &lt; {decimal/@min-digits} || size &gt; {decimal/@max-digits}) return -1;
</xsl:text>
    <xsl:text>  let n = 0;
  for (let i = start; i &lt; w.length; i++) {
</xsl:text>
    <xsl:text expand-text="yes">    const digit = w[i] - {decimal/@zero};
    if (digit &lt; 0 || digit &gt;= {decimal/@radix}) return -1;
    n = n * {decimal/@radix} + digit;
</xsl:text>
    <xsl:text>  }
</xsl:text>
    <xsl:text expand-text="yes">  return n &lt; {@min} || n &gt; {@max} ? -2 : n;
</xsl:text>
    <xsl:text>}
</xsl:text>
  </xsl:template>

  <xsl:template match="case">
    <xsl:value-of select="if (position() = 1) then '    if (' else ' else if ('"/>
    <xsl:apply-templates select="*[1]"/>
    <xsl:text>) {
</xsl:text>
    <xsl:apply-templates select="*[2]"/>
    <xsl:text>    }</xsl:text>
  </xsl:template>

  <xsl:template match="any">
    <xsl:for-each select="*">
      <xsl:if test="position() gt 1"><xsl:text> || </xsl:text></xsl:if>
      <xsl:apply-templates select="."/>
    </xsl:for-each>
  </xsl:template>

  <xsl:template match="equal | prefix">
    <xsl:text>(w.length </xsl:text>
    <xsl:value-of select="if (self::equal) then '===' else '&gt;='"/>
    <xsl:text> </xsl:text><xsl:value-of select="literal/@size"/>
    <xsl:for-each select="literal/byte">
      <xsl:text expand-text="yes"> &amp;&amp; w[{position() - 1}] === {.}</xsl:text>
    </xsl:for-each>
    <xsl:text>)</xsl:text>
  </xsl:template>

  <xsl:template match="set-verbose">
    <xsl:text>      verbose = true;
      continue;
</xsl:text>
  </xsl:template>
  <xsl:template match="append-rest">
    <xsl:text>      for (let j = i + 1; j &lt; words.length; j++) files[count++] = j + 1;
      break;
</xsl:text>
  </xsl:template>
  <xsl:template match="read-next">
    <xsl:text expand-text="yes">      if (i + 1 === words.length) return diagnostic("missing-jobs", i + 1, {../equal/literal/@size});
</xsl:text>
    <xsl:text>      w = words[++i];
      offset = 0;
</xsl:text>
  </xsl:template>
  <xsl:template match="read-suffix">
    <xsl:text expand-text="yes">      offset = {../prefix/literal/@size};
</xsl:text>
  </xsl:template>
  <xsl:template match="reject-unknown">
    <xsl:text>      if (w.length &gt; 1 &amp;&amp; w[0] === 45) return diagnostic("unknown-option", i + 1, 0);
</xsl:text>
  </xsl:template>
  <xsl:template match="append-word">
    <xsl:text>      files[count++] = i + 1;
      continue;
</xsl:text>
  </xsl:template>
</xsl:stylesheet>
