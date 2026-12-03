import{C as o,o as n,c as s,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"Node set operators","description":"","frontmatter":{"title":"Node set operators"},"headers":[],"relativePath":"reference/xpath-reference/node-sets.md","filePath":"reference/xpath-reference/node-sets.md"}'),i={name:"reference/xpath-reference/node-sets.md"},m=Object.assign(i,{setup(l){const a={engine:"xpath",program:`declare namespace svg = "http://www.w3.org/2000/svg";
string(((/svg:svg/svg:symbol[@id="check"] | /svg:svg/svg:symbol[@id="warning"]) except /svg:svg/svg:symbol[last()])/@id)`,inputXml:`<svg xmlns="http://www.w3.org/2000/svg">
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
`,method:"text"};return(c,e)=>{const r=o("BookExercise");return n(),s("div",null,[e[0]||(e[0]=t("",5)),d(r,{config:a,expanded:""}),e[1]||(e[1]=t("",3))])}}});export{p as __pageData,m as default};
