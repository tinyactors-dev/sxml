import{_ as t,C as n,o as r,c as p,a2 as e,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"Parse C into a tree","description":"","frontmatter":{},"headers":[],"relativePath":"book/c-parse.md","filePath":"book/c-parse.md"}'),h={name:"book/c-parse.md"};function l(o,s,k,d,c,u){const a=n("BookExercise");return r(),p("div",null,[s[0]||(s[0]=e("",5)),i(a,{config:{engine:"xquery",program:`let $grammar := "
sum: product, (-'+', product)*.
product: integer, (-'*', integer)*.
integer: ['0'-'9']+.
"
return invisible-xml($grammar)("3+4*5")`,method:"xml"}}),s[1]||(s[1]=e("",3)),i(a,{config:{engine:"xpath",program:"/translation-unit/function/block/return",source:"c-lab/syntax.xml",method:"xml"}}),s[2]||(s[2]=e("",5))])}const E=t(h,[["render",l]]);export{m as __pageData,E as default};
