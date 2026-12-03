import{C as r,o,c as l,j as t,a as s,E as i,a2 as c}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xsl:choose","description":"","frontmatter":{"title":"xsl:choose"},"headers":[],"relativePath":"reference/xslt-reference/choose.md","filePath":"reference/xslt-reference/choose.md"}'),h={name:"reference/xslt-reference/choose.md"},u=Object.assign(h,{setup(d){const a={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <xsl:choose>
      <xsl:when test="count(svg:svg/svg:symbol) = 1"><xsl:text>Single</xsl:text></xsl:when>
      <xsl:otherwise><xsl:text>Several</xsl:text></xsl:otherwise>
    </xsl:choose>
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
`};return(p,e)=>{const n=r("BookExercise");return o(),l("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-choose",tabindex:"-1"},[s("xsl:choose "),t("a",{class:"header-anchor",href:"#xsl-choose","aria-label":'Permalink to "xsl:choose"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Run the first matching xsl:when branch, or the xsl:otherwise branch when present and no test matches.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[s("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),i(n,{config:a,expanded:""}),e[3]||(e[3]=c("",11))])}}});export{m as __pageData,u as default};
