import{C as n,o as l,c as o,j as t,a,E as i,a2 as d}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xsl:array","description":"","frontmatter":{"title":"xsl:array"},"headers":[],"relativePath":"reference/xslt-reference/array.md","filePath":"reference/xslt-reference/array.md"}'),c={name:"reference/xslt-reference/array.md"},x=Object.assign(c,{setup(p){const r={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <xsl:variable name="values" as="array(*)">
      <xsl:array>
        <xsl:array-member select="1 to 3"/>
      </xsl:array>
    </xsl:variable>
    <xsl:value-of select="count($values?1)"/>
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
`};return(h,e)=>{const s=n("BookExercise");return l(),o("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-array",tabindex:"-1"},[a("xsl:array "),t("a",{class:"header-anchor",href:"#xsl-array","aria-label":'Permalink to "xsl:array"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Construct an array from values or explicitly constructed members. Use it when member boundaries must survive sequence flattening.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[a("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),i(s,{config:r,expanded:""}),e[3]||(e[3]=d('<details class="details custom-block"><summary>Expected result</summary><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>3</span></span></code></pre></div></details><h2 id="attributes" tabindex="-1">Attributes <a class="header-anchor" href="#attributes" aria-label="Permalink to &quot;Attributes&quot;">​</a></h2><table tabindex="0"><thead><tr><th>Name</th><th>Value</th><th>Required</th><th>Default</th></tr></thead><tbody><tr><td><code>for-each</code></td><td><code>expression</code></td><td>—</td><td>—</td></tr><tr><td><code>select</code></td><td><code>expression</code></td><td>—</td><td>—</td></tr></tbody></table><p>See <a href="/reference/xslt-reference/standard-attributes">standard attributes</a> for scoped settings and the draft for conditional requirements.</p><h2 id="where-it-can-appear" tabindex="-1">Where it can appear <a class="header-anchor" href="#where-it-can-appear" aria-label="Permalink to &quot;Where it can appear&quot;">​</a></h2><p>sequence constructor</p><h2 id="child-content" tabindex="-1">Child content <a class="header-anchor" href="#child-content" aria-label="Permalink to &quot;Child content&quot;">​</a></h2><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>sequence-constructor</span></span></code></pre></div><p>In the content model, <code>?</code> marks an optional part, <code>*</code> allows zero or more, and <code>+</code> requires at least one.</p><p><a href="https://qt4cg.org/specifications/xslt-40/Overview.html#element-array" target="_blank" rel="noreferrer">Section in the XSLT 4.0 draft</a></p><p><a href="/reference/xslt-reference/">Back to the XSLT language reference</a></p>',11))])}}});export{u as __pageData,x as default};
