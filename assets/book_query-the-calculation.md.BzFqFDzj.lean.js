import{_ as t,C as n,o as l,c as h,a2 as i,E as e}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"Interrogate the compiler with XQuery","description":"","frontmatter":{},"headers":[],"relativePath":"book/query-the-calculation.md","filePath":"book/query-the-calculation.md"}'),p={name:"book/query-the-calculation.md"};function r(k,s,d,o,E,c){const a=n("BookExercise");return l(),h("div",null,[s[0]||(s[0]=i("",4)),e(a,{config:{engine:"xquery",program:`<review>{
  for $cell in /program/cells/cell[@id = ("C11", "D11", "E11")]
  return <step cell="{$cell/@id}"
               reads="{string-join(distinct-values($cell//read/@cell), " ")}"/>
}</review>`,source:"base/program.xml",method:"xml"}}),s[1]||(s[1]=i("",6)),e(a,{config:{engine:"xquery",program:`let $cells := map:merge(/program/cells/cell ! map:entry(string(@id), .))
let $inputs := /program/interface/input/@cell ! string()
return string-join(
  for $id in ("D11", "D12")
  let $changed := $cells($id)//read/@cell[. = $inputs]
  return $id || ": " || string-join(distinct-values($changed), " "),
  codepoints-to-string(10))`,source:"base/program.xml",method:"text"}}),s[2]||(s[2]=i("",3))])}const y=t(p,[["render",r]]);export{u as __pageData,y as default};
