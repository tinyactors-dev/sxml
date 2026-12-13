import{C as l,o as n,c as r,a2 as t,E as o}from"./chunks/framework.BQHtOixh.js";const c=JSON.parse('{"title":"Text value templates","description":"","frontmatter":{"title":"Text value templates"},"headers":[],"relativePath":"reference/xslt-reference/text-value-templates.md","filePath":"reference/xslt-reference/text-value-templates.md"}'),i={name:"reference/xslt-reference/text-value-templates.md"},m=Object.assign(i,{setup(p){const a={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:template match="/">
    <xsl:text expand-text="yes">Icons: {count(svg:svg/svg:symbol)}</xsl:text>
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
`};return(x,e)=>{const s=l("BookExercise");return n(),r("div",null,[e[0]||(e[0]=t("",5)),o(s,{config:a,expanded:""}),e[1]||(e[1]=t("",3))])}}});export{c as __pageData,m as default};
