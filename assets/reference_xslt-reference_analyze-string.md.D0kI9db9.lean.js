import{C as r,o as l,c as o,j as t,a,E as i,a2 as d}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xsl:analyze-string","description":"","frontmatter":{"title":"xsl:analyze-string"},"headers":[],"relativePath":"reference/xslt-reference/analyze-string.md","filePath":"reference/xslt-reference/analyze-string.md"}'),c={name:"reference/xslt-reference/analyze-string.md"},g=Object.assign(c,{setup(h){const s={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <xsl:analyze-string select="'12 cm'" regex="[0-9]+">
      <xsl:matching-substring><xsl:value-of select="'[' || . || ']'"/></xsl:matching-substring>
      <xsl:non-matching-substring><xsl:value-of select="."/></xsl:non-matching-substring>
    </xsl:analyze-string>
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
`};return(p,e)=>{const n=r("BookExercise");return l(),o("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-analyze-string",tabindex:"-1"},[a("xsl:analyze-string "),t("a",{class:"header-anchor",href:"#xsl-analyze-string","aria-label":'Permalink to "xsl:analyze-string"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Process regular-expression matches and the substrings between matches using separate sequence constructors.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[a("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),i(n,{config:s,expanded:""}),e[3]||(e[3]=d("",11))])}}});export{m as __pageData,g as default};
