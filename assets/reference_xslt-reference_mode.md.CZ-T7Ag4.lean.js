import{C as r,o as s,c as n,j as t,a as d,E as c,a2 as l}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xsl:mode","description":"","frontmatter":{"title":"xsl:mode"},"headers":[],"relativePath":"reference/xslt-reference/mode.md","filePath":"reference/xslt-reference/mode.md"}'),i={name:"reference/xslt-reference/mode.md"},u=Object.assign(i,{setup(p){const o={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="xml" omit-xml-declaration="yes"/>
  <xsl:mode on-no-match="shallow-copy"/>
  <xsl:strip-space elements="*"/>
  <xsl:template match="svg:symbol"/>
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
`};return(h,e)=>{const a=r("BookExercise");return s(),n("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-mode",tabindex:"-1"},[d("xsl:mode "),t("a",{class:"header-anchor",href:"#xsl-mode","aria-label":'Permalink to "xsl:mode"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Configure a set of template rules. Use on-no-match to choose the built-in behavior for items that have no matching explicit rule.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[d("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),c(a,{config:o,expanded:""}),e[3]||(e[3]=l("",11))])}}});export{x as __pageData,u as default};
