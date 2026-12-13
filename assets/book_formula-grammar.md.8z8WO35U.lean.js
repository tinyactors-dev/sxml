import{_ as h,C as e,o as n,c as l,a2 as i,E as t}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"Give formulas a grammar","description":"","frontmatter":{},"headers":[],"relativePath":"book/formula-grammar.md","filePath":"book/formula-grammar.md"}'),k={name:"book/formula-grammar.md"};function p(r,s,E,d,o,g){const a=e("BookExercise");return n(),l("div",null,[s[0]||(s[0]=i("",7)),t(a,{config:{engine:"xpath",program:'invisible-xml(unparsed-text("tiny.ixml"))("B11+2")',method:"xml",resources:["tiny.ixml"]}}),s[1]||(s[1]=i("",6)),t(a,{config:{engine:"xpath",program:'invisible-xml(unparsed-text("formula.ixml"))("B11+D11*2")',method:"xml",resources:["formula.ixml"]}}),s[2]||(s[2]=i("",6)),t(a,{config:{engine:"xpath",program:'invisible-xml(unparsed-text("formula.ixml"))("B11*")',method:"xml",resources:["formula.ixml"]}}),s[3]||(s[3]=i("",5)),t(a,{config:{engine:"xquery",program:`declare namespace m="http://schemas.openxmlformats.org/spreadsheetml/2006/main";
let $parse := invisible-xml(unparsed-text("formula.ixml"))
for $cell in //m:c[@r = ("D11", "D12")]
let $tree := $parse(string($cell/m:f))
return <formula cell="{$cell/@r}">
  {$tree//call/@name, $tree//reference}
</formula>`,source:"xl/worksheets/sheet1.xml",method:"xml",resources:["formula.ixml"]}}),s[4]||(s[4]=i("",8))])}const c=h(k,[["render",p]]);export{u as __pageData,c as default};
