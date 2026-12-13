import{C as r,o as n,c as l,j as t,a,E as d,a2 as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xsl:value-of","description":"","frontmatter":{"title":"xsl:value-of"},"headers":[],"relativePath":"reference/xslt-reference/value-of.md","filePath":"reference/xslt-reference/value-of.md"}'),c={name:"reference/xslt-reference/value-of.md"},f=Object.assign(c,{setup(p){const s={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <xsl:value-of select="svg:svg/svg:symbol/@id" separator=", "/>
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
`};return(h,e)=>{const o=r("BookExercise");return n(),l("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-value-of",tabindex:"-1"},[a("xsl:value-of "),t("a",{class:"header-anchor",href:"#xsl-value-of","aria-label":'Permalink to "xsl:value-of"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Construct a text node from selected values, joining multiple items with the chosen separator.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[a("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),d(o,{config:s,expanded:""}),e[3]||(e[3]=i("",11))])}}});export{m as __pageData,f as default};
