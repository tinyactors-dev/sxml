import{C as s,o as n,c as o,a2 as e,E as d}from"./chunks/framework.BQHtOixh.js";const h=JSON.parse('{"title":"Match patterns","description":"","frontmatter":{"title":"Match patterns"},"headers":[],"relativePath":"reference/xslt-reference/patterns.md","filePath":"reference/xslt-reference/patterns.md"}'),c={name:"reference/xslt-reference/patterns.md"},m=Object.assign(c,{setup(i){const a={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="text" omit-xml-declaration="yes"/>
  <xsl:strip-space elements="*"/>
  <xsl:template match="/">
    <xsl:apply-templates select="svg:svg/svg:symbol"/>
  </xsl:template>
  <xsl:template match="svg:symbol[@id='check']">
    <xsl:value-of select="'Matched ' || @id"/>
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
`};return(l,t)=>{const r=s("BookExercise");return n(),o("div",null,[t[0]||(t[0]=e("",5)),d(r,{config:a,expanded:""}),t[1]||(t[1]=e("",3))])}}});export{h as __pageData,m as default};
