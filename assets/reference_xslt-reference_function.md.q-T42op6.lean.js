import{I as c}from"./chunks/IconExercisePreview.BlzRWLQ0.js";import{C as l,o as i,c as p,j as t,a,E as n,w as h,a2 as f}from"./chunks/framework.BQHtOixh.js";const v=JSON.parse('{"title":"xsl:function","description":"","frontmatter":{"title":"xsl:function"},"headers":[],"relativePath":"reference/xslt-reference/function.md","filePath":"reference/xslt-reference/function.md"}'),m={name:"reference/xslt-reference/function.md"},w=Object.assign(m,{setup(u){const r={engine:"xslt",program:`<xsl:stylesheet version="4.0"
  xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
  xmlns:xs="http://www.w3.org/2001/XMLSchema"
  xmlns:f="urn:reference:examples"
  xmlns:svg="http://www.w3.org/2000/svg" exclude-result-prefixes="xs f svg">
  <xsl:output method="json" omit-xml-declaration="yes"/>
  <xsl:function name="f:needs-theme">
    <xsl:param name="icon"/>
    <xsl:sequence select="$icon//svg:path[starts-with(@fill, '#')] => exists()"/>
  </xsl:function>
  <xsl:template match="/">
    <xsl:sequence select="array {
      svg:svg/svg:symbol[f:needs-theme(.)]/@id ! string(.)
    }"/>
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
`};return(x,e)=>{const s=l("BookExercise");return i(),p("div",null,[e[0]||(e[0]=t("h1",{id:"xsl-function",tabindex:"-1"},[a("xsl:function "),t("a",{class:"header-anchor",href:"#xsl-function","aria-label":'Permalink to "xsl:function"'},"​")],-1)),e[1]||(e[1]=t("p",null,"Define a stylesheet function callable from XPath. Give it a namespace-qualified name and declare its parameters with xsl:param.",-1)),e[2]||(e[2]=t("h2",{id:"try-it",tabindex:"-1"},[a("Try it "),t("a",{class:"header-anchor",href:"#try-it","aria-label":'Permalink to "Try it"'},"​")],-1)),n(s,{config:r,expanded:""},{preview:h(({source:d,output:o})=>[n(c,{source:d,output:o},null,8,["source","output"])]),_:1}),e[3]||(e[3]=f("",11))])}}});export{v as __pageData,w as default};
