import{C as s,o as l,c as n,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"Attribute value templates","description":"","frontmatter":{"title":"Attribute value templates"},"headers":[],"relativePath":"reference/xslt-reference/attribute-value-templates.md","filePath":"reference/xslt-reference/attribute-value-templates.md"}'),o={name:"reference/xslt-reference/attribute-value-templates.md"},m=Object.assign(o,{setup(c){const a={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <report icons="{count(svg:svg/svg:symbol)}"/>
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
`};return(d,e)=>{const r=s("BookExercise");return l(),n("div",null,[e[0]||(e[0]=t('<h1 id="attribute-value-templates" tabindex="-1">Attribute value templates <a class="header-anchor" href="#attribute-value-templates" aria-label="Permalink to &quot;Attribute value templates&quot;">​</a></h1><p>Interpolate an XPath result inside an attribute that accepts a template, including an ordinary attribute on a literal result element.</p><h2 id="syntax" tabindex="-1">Syntax <a class="header-anchor" href="#syntax" aria-label="Permalink to &quot;Syntax&quot;">​</a></h2><table tabindex="0"><thead><tr><th>Syntax</th><th>Behavior</th></tr></thead><tbody><tr><td><code>{expression}</code></td><td>Evaluate the expression and insert its string result. An XSLT instruction attribute such as select already takes an XPath expression directly.</td></tr><tr><td><code>{{ and }}</code></td><td>Write a literal opening or closing brace.</td></tr></tbody></table><h2 id="try-it" tabindex="-1">Try it <a class="header-anchor" href="#try-it" aria-label="Permalink to &quot;Try it&quot;">​</a></h2>',5)),i(r,{config:a,expanded:""}),e[1]||(e[1]=t('<details class="details custom-block"><summary>Expected result</summary><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>&lt;report icons=&quot;3&quot;/&gt;</span></span></code></pre></div></details><p><a href="https://qt4cg.org/specifications/xslt-40/Overview.html#attribute-value-templates" target="_blank" rel="noreferrer">Section in the XSLT 4.0 draft</a></p><p><a href="/reference/xslt-reference/">Back to the XSLT language reference</a></p>',3))])}}});export{u as __pageData,m as default};
