import{C as s,o as n,c as o,a2 as e,E as d}from"./chunks/framework.BQHtOixh.js";const h=JSON.parse('{"title":"Match patterns","description":"","frontmatter":{"title":"Match patterns"},"headers":[],"relativePath":"reference/xslt-reference/patterns.md","filePath":"reference/xslt-reference/patterns.md"}'),c={name:"reference/xslt-reference/patterns.md"},m=Object.assign(c,{setup(i){const a={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:strip-space elements="*"/>
  <xsl:template match="/">
    <xsl:apply-templates select="svg:svg/svg:symbol"/>
  </xsl:template>
  <xsl:template match="svg:symbol[@id='check']">
    <xsl:value-of select="'Matched ' || @id"/>
  </xsl:template>
</xsl:stylesheet>`,inputXml:`<svg xmlns="http://www.w3.org/2000/svg">
  <symbol id="search" viewBox="0 0 24 24">
    <path fill="currentColor"
      d="M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z"/>
  </symbol>
  <symbol id="check" viewBox="0 0 24 24">
    <path fill="currentColor" d="m3 12 2-2 5 5L19 6l2 2-11 11z"/>
  </symbol>
  <symbol id="warning" viewBox="0 0 24 24">
    <path fill="#f97316" fill-rule="evenodd"
      d="M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z"/>
  </symbol>
</svg>
`};return(l,t)=>{const r=s("BookExercise");return n(),o("div",null,[t[0]||(t[0]=e('<h1 id="match-patterns" tabindex="-1">Match patterns <a class="header-anchor" href="#match-patterns" aria-label="Permalink to &quot;Match patterns&quot;">​</a></h1><p>Write a test for a candidate item in match, count, from, or a grouping boundary. XPath expressions used inside a pattern follow the XPath reference.</p><h2 id="syntax" tabindex="-1">Syntax <a class="header-anchor" href="#syntax" aria-label="Permalink to &quot;Syntax&quot;">​</a></h2><table tabindex="0"><thead><tr><th>Syntax</th><th>Behavior</th></tr></thead><tbody><tr><td><code>svg:symbol, *, Q{uri}symbol, @id, text()</code></td><td>Match a name, wildcard, or supported item or node-kind test.</td></tr><tr><td><code>svg:symbol[condition]</code></td><td>Require a predicate to succeed for a candidate. Numeric predicates in node patterns can depend on position among matching siblings.</td></tr><tr><td><code>/, svg:svg/svg:symbol, svg:svg//svg:symbol</code></td><td>Constrain a match by the root, parent chain or an ancestor relationship.</td></tr><tr><td><code>A | B, A union B</code></td><td>Match when either subpattern matches.</td></tr><tr><td><code>A intersect B, A except B</code></td><td>Match both subpatterns, or match the left one and exclude items matched by the right one.</td></tr><tr><td><code>.[predicate], atomic(xs:integer | xs:decimal)</code></td><td>Test any candidate item with a predicate or match atomic values by type.</td></tr><tr><td><code>map {&#39;key&#39;: ., *}, record(f:type)</code></td><td>Match a map by its entries or a record by its named type. The trailing * in a map pattern allows other keys.</td></tr><tr><td><code>array(.+), jnode(&#39;key&#39;, .), empty-sequence()</code></td><td>Match an array’s members or a structured node by key and value pattern. Within structural patterns, ?, * and + express cardinality.</td></tr><tr><td><code>doc(&#39;uri&#39;), id(&#39;value&#39;), element-with-id(&#39;value&#39;), key(&#39;index&#39;,&#39;value&#39;), root()</code></td><td>Use a permitted rooted function call at the start of a pattern, subject to the grammar’s argument constraints.</td></tr></tbody></table><h2 id="try-it" tabindex="-1">Try it <a class="header-anchor" href="#try-it" aria-label="Permalink to &quot;Try it&quot;">​</a></h2>',5)),d(r,{config:a,expanded:""}),t[1]||(t[1]=e('<details class="details custom-block"><summary>Expected result</summary><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>Matched check</span></span></code></pre></div></details><p><a href="https://qt4cg.org/specifications/xslt-40/Overview.html#pattern-syntax" target="_blank" rel="noreferrer">Section in the XSLT 4.0 draft</a></p><p><a href="/reference/xslt-reference/">Back to the XSLT language reference</a></p>',3))])}}});export{h as __pageData,m as default};
