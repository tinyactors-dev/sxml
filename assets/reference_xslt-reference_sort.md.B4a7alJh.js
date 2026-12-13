import{C as s,o as d,c as n,j as t,a as r,E as l,a2 as c}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xsl:sort","description":"","frontmatter":{"title":"xsl:sort"},"headers":[],"relativePath":"reference/xslt-reference/sort.md","filePath":"reference/xslt-reference/sort.md"}'),i={name:"reference/xslt-reference/sort.md"},m=Object.assign(i,{setup(h){const a={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <xsl:for-each select="svg:svg/svg:symbol">
      <xsl:sort select="string-length(@id)" order="descending"/>
      <xsl:value-of select="@id || (if (position() lt last()) then ' ' else '')"/>
    </xsl:for-each>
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
`};return(p,e)=>{const o=s("BookExercise");return d(),n("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-sort",tabindex:"-1"},[r("xsl:sort "),t("a",{class:"header-anchor",href:"#xsl-sort","aria-label":'Permalink to "xsl:sort"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Define a sort key for the enclosing sort-capable instruction. Put keys ahead of the processing body, with the primary key first.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[r("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),l(o,{config:a,expanded:""}),e[3]||(e[3]=c('<details class="details custom-block"><summary>Expected result</summary><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>warning search check</span></span></code></pre></div></details><h2 id="attributes" tabindex="-1">Attributes <a class="header-anchor" href="#attributes" aria-label="Permalink to &quot;Attributes&quot;">​</a></h2><table tabindex="0"><thead><tr><th>Name</th><th>Value</th><th>Required</th><th>Default</th></tr></thead><tbody><tr><td><code>select</code></td><td><code>expression</code></td><td>—</td><td>—</td></tr><tr><td><code>lang</code></td><td><code>AVT of language</code></td><td>—</td><td>—</td></tr><tr><td><code>order</code></td><td><code>AVT of ascending | descending</code></td><td>—</td><td><code>&#39;ascending&#39;</code></td></tr><tr><td><code>collation</code></td><td><code>AVT of uri</code></td><td>—</td><td>—</td></tr><tr><td><code>stable</code></td><td><code>AVT of boolean</code></td><td>—</td><td><code>&#39;yes&#39;</code></td></tr><tr><td><code>case-order</code></td><td><code>AVT of upper-first | lower-first</code></td><td>—</td><td>—</td></tr><tr><td><code>data-type</code></td><td><code>AVT of text | number | eqname</code></td><td>—</td><td>—</td></tr></tbody></table><p>See <a href="/reference/xslt-reference/standard-attributes">standard attributes</a> for scoped settings and the draft for conditional requirements.</p><h2 id="where-it-can-appear" tabindex="-1">Where it can appear <a class="header-anchor" href="#where-it-can-appear" aria-label="Permalink to &quot;Where it can appear&quot;">​</a></h2><p><a href="/reference/xslt-reference/apply-templates"><code>xsl:apply-templates</code></a>, <a href="/reference/xslt-reference/for-each"><code>xsl:for-each</code></a>, <a href="/reference/xslt-reference/for-each-group"><code>xsl:for-each-group</code></a>, <a href="/reference/xslt-reference/perform-sort"><code>xsl:perform-sort</code></a></p><h2 id="child-content" tabindex="-1">Child content <a class="header-anchor" href="#child-content" aria-label="Permalink to &quot;Child content&quot;">​</a></h2><div class="language-text vp-adaptive-theme"><button title="Copy Code" class="copy"></button><span class="lang">text</span><pre class="shiki shiki-themes github-light github-dark vp-code" tabindex="0"><code><span class="line"><span>sequence-constructor</span></span></code></pre></div><p>In the content model, <code>?</code> marks an optional part, <code>*</code> allows zero or more, and <code>+</code> requires at least one.</p><p><a href="https://qt4cg.org/specifications/xslt-40/Overview.html#element-sort" target="_blank" rel="noreferrer">Section in the XSLT 4.0 draft</a></p><p><a href="/reference/xslt-reference/">Back to the XSLT language reference</a></p>',11))])}}});export{x as __pageData,m as default};
