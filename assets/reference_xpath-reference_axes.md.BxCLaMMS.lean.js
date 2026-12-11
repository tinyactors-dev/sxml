import{C as n,o as r,c as a,a2 as t,E as s}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"Axes","description":"","frontmatter":{"title":"Axes"},"headers":[],"relativePath":"reference/xpath-reference/axes.md","filePath":"reference/xpath-reference/axes.md"}'),i={name:"reference/xpath-reference/axes.md"},g=Object.assign(i,{setup(c){const d={engine:"xpath",program:`declare namespace svg = "http://www.w3.org/2000/svg";
string(/svg:svg/svg:symbol[@id="warning"]/preceding-sibling::svg:symbol[1]/@id)`,inputXml:`<svg xmlns="http://www.w3.org/2000/svg">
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
`,method:"text"};return(l,e)=>{const o=n("BookExercise");return r(),a("div",null,[e[0]||(e[0]=t("",5)),s(o,{config:d,expanded:""}),e[1]||(e[1]=t("",3))])}}});export{p as __pageData,g as default};
