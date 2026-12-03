import{C as o,o as i,c as n,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:list","description":"","frontmatter":{"title":"xs:list"},"headers":[],"relativePath":"reference/xsd-reference/list.md","filePath":"reference/xsd-reference/list.md"}'),l={name:"reference/xsd-reference/list.md"},u=Object.assign(l,{setup(c){const s={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="counts"><xs:simpleType>
    <xs:list itemType="xs:positiveInteger"/>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<counts>2  5 7</counts>",inlineResources:{}},a="<counts>2 0 7</counts>";return(h,e)=>{const r=o("BookExercise");return i(),n("div",null,[e[0]||(e[0]=t("",7)),d(r,{config:s,"alternate-xml":a,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
