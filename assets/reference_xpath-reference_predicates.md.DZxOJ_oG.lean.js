import{I as o}from"./chunks/IconExercisePreview.BlzRWLQ0.js";import{C as d,o as c,c as l,a2 as t,E as a,w as p}from"./chunks/framework.BQHtOixh.js";const _=JSON.parse('{"title":"Predicates and positions","description":"","frontmatter":{"title":"Predicates and positions"},"headers":[],"relativePath":"reference/xpath-reference/predicates.md","filePath":"reference/xpath-reference/predicates.md"}'),h={name:"reference/xpath-reference/predicates.md"},g=Object.assign(h,{setup(m){const s={engine:"xpath",program:`declare namespace svg = "http://www.w3.org/2000/svg";

array {
  /svg:svg/svg:symbol[.//svg:path[starts-with(@fill, '#')]]
    /@id ! string(.)
}`,inputXml:`<svg xmlns="http://www.w3.org/2000/svg">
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
`,method:"json"};return(u,e)=>{const r=d("BookExercise");return c(),l("div",null,[e[0]||(e[0]=t("",5)),a(r,{config:s,expanded:""},{preview:p(({source:i,output:n})=>[a(o,{source:i,output:n},null,8,["source","output"])]),_:1}),e[1]||(e[1]=t("",3))])}}});export{_ as __pageData,g as default};
