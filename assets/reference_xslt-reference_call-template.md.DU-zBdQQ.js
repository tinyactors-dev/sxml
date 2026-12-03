import{C as n,o as r,c as o,j as t,a,E as i,a2 as c}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xsl:call-template","description":"","frontmatter":{"title":"xsl:call-template"},"headers":[],"relativePath":"reference/xslt-reference/call-template.md","filePath":"reference/xslt-reference/call-template.md"}'),d={name:"reference/xslt-reference/call-template.md"},u=Object.assign(d,{setup(p){const l={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <xsl:call-template name="label"><xsl:with-param name="id" select="'check'"/></xsl:call-template>
  </xsl:template>
  <xsl:template name="label">
    <xsl:param name="id" required="yes"/>
    <xsl:value-of select="'Icon ' || $id"/>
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
`};return(m,e)=>{const s=n("BookExercise");return r(),o("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-call-template",tabindex:"-1"},[a("xsl:call-template "),t("a",{class:"header-anchor",href:"#xsl-call-template","aria-label":'Permalink to "xsl:call-template"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Invoke a template by name. Use with-param to pass values while retaining the caller’s focus.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[a("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),i(s,{config:l,expanded:""}),e[3]||(e[3]=c('<details class="details custom-block"><summary>Expected result</summary><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>Icon check</span></span></code></pre></div></details><h2 id="attributes" tabindex="-1">Attributes <a class="header-anchor" href="#attributes" aria-label="Permalink to &quot;Attributes&quot;">​</a></h2><table tabindex="0"><thead><tr><th>Name</th><th>Value</th><th>Required</th><th>Default</th></tr></thead><tbody><tr><td><code>name</code></td><td><code>eqname</code></td><td>Yes</td><td>—</td></tr></tbody></table><p>See <a href="/reference/xslt-reference/standard-attributes">standard attributes</a> for scoped settings and the draft for conditional requirements.</p><h2 id="where-it-can-appear" tabindex="-1">Where it can appear <a class="header-anchor" href="#where-it-can-appear" aria-label="Permalink to &quot;Where it can appear&quot;">​</a></h2><p>sequence constructor</p><h2 id="child-content" tabindex="-1">Child content <a class="header-anchor" href="#child-content" aria-label="Permalink to &quot;Child content&quot;">​</a></h2><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>xsl:with-param*</span></span></code></pre></div><p>In the content model, <code>?</code> marks an optional part, <code>*</code> allows zero or more, and <code>+</code> requires at least one.</p><p><a href="https://qt4cg.org/specifications/xslt-40/Overview.html#element-call-template" target="_blank" rel="noreferrer">Section in the XSLT 4.0 draft</a></p><p><a href="/reference/xslt-reference/">Back to the XSLT language reference</a></p>',11))])}}});export{x as __pageData,u as default};
