import{_ as i,C as t,o as n,c as l,a2 as e,E as h}from"./chunks/framework.BQHtOixh.js";const g=JSON.parse('{"title":"Build the web app","description":"","frontmatter":{},"headers":[],"relativePath":"book/web-app.md","filePath":"book/web-app.md"}'),o={name:"book/web-app.md"};function p(r,s,d,c,k,u){const a=t("BookExercise");return n(),l("div",null,[s[0]||(s[0]=e("",15)),h(a,{config:{engine:"xquery",program:`copy $doc := .
    modify replace value of node $doc/interface/input[@name="MonthlyExtra"]/@label
      with "Recurring extra payment ($)"
    return $doc`,method:"xml",source:"interface-base.xml"}}),s[1]||(s[1]=e("",2))])}const y=i(o,[["render",p]]);export{g as __pageData,y as default};
