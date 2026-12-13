import{C as s,o as a,c as n,a2 as t,E as o}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"Literal result elements","description":"","frontmatter":{"title":"Literal result elements"},"headers":[],"relativePath":"reference/xslt-reference/literal-result-elements.md","filePath":"reference/xslt-reference/literal-result-elements.md"}'),i={name:"reference/xslt-reference/literal-result-elements.md"},h=Object.assign(i,{setup(d){const l={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <report><count><xsl:value-of select="count(svg:svg/svg:symbol)"/></count></report>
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
`};return(c,e)=>{const r=s("BookExercise");return a(),n("div",null,[e[0]||(e[0]=t('<h1 id="literal-result-elements" tabindex="-1">Literal result elements <a class="header-anchor" href="#literal-result-elements" aria-label="Permalink to &quot;Literal result elements&quot;">​</a></h1><p>Write output elements directly inside the stylesheet. XSLT constructs the corresponding element and evaluates any applicable value templates.</p><h2 id="syntax" tabindex="-1">Syntax <a class="header-anchor" href="#syntax" aria-label="Permalink to &quot;Syntax&quot;">​</a></h2><table tabindex="0"><thead><tr><th>Syntax</th><th>Behavior</th></tr></thead><tbody><tr><td><code>&lt;report&gt;...&lt;/report&gt;</code></td><td>Construct output with the written expanded name. Keep the element in the desired result namespace.</td></tr><tr><td><code>xsl:use-attribute-sets</code></td><td>Apply named sets while constructing the result element.</td></tr><tr><td><code>xsl:type, xsl:validation</code></td><td>Set schema-aware typing or validation where supported.</td></tr></tbody></table><h2 id="try-it" tabindex="-1">Try it <a class="header-anchor" href="#try-it" aria-label="Permalink to &quot;Try it&quot;">​</a></h2>',5)),o(r,{config:l,expanded:""}),e[1]||(e[1]=t('<details class="details custom-block"><summary>Expected result</summary><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>&lt;report&gt;&lt;count&gt;3&lt;/count&gt;&lt;/report&gt;</span></span></code></pre></div></details><p><a href="https://qt4cg.org/specifications/xslt-40/Overview.html#literal-result-element" target="_blank" rel="noreferrer">Section in the XSLT 4.0 draft</a></p><p><a href="/reference/xslt-reference/">Back to the XSLT language reference</a></p>',3))])}}});export{p as __pageData,h as default};
