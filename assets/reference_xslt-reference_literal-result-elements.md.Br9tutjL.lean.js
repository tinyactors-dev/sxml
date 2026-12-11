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
`};return(c,e)=>{const r=s("BookExercise");return a(),n("div",null,[e[0]||(e[0]=t("",5)),o(r,{config:l,expanded:""}),e[1]||(e[1]=t("",3))])}}});export{p as __pageData,h as default};
