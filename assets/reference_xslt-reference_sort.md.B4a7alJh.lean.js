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
`};return(p,e)=>{const o=s("BookExercise");return d(),n("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-sort",tabindex:"-1"},[r("xsl:sort "),t("a",{class:"header-anchor",href:"#xsl-sort","aria-label":'Permalink to "xsl:sort"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Define a sort key for the enclosing sort-capable instruction. Put keys ahead of the processing body, with the primary key first.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[r("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),l(o,{config:a,expanded:""}),e[3]||(e[3]=c("",11))])}}});export{x as __pageData,m as default};
