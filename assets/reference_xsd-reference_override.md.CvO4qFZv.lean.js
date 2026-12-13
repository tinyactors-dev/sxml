import{C as n,o as r,c as h,a2 as s,E as l}from"./chunks/framework.BQHtOixh.js";const k=JSON.parse('{"title":"xs:override","description":"","frontmatter":{"title":"xs:override"},"headers":[],"relativePath":"reference/xsd-reference/override.md","filePath":"reference/xsd-reference/override.md"}'),d={name:"reference/xsd-reference/override.md"},m=Object.assign(d,{setup(o){const t={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:override schemaLocation="types.xsd">
    <xs:simpleType name="Code"><xs:restriction base="xs:integer"/></xs:simpleType>
  </xs:override>
</xs:schema>`,inputXml:"<code>123</code>",inlineResources:{"types.xsd":`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Code"><xs:restriction base="xs:string"/></xs:simpleType>
  <xs:element name="code" type="Code"/>
</xs:schema>`}},i="<code>ABC</code>";return(p,e)=>{const a=n("BookExercise");return r(),h("div",null,[e[0]||(e[0]=s("",7)),l(a,{config:t,"alternate-xml":i,expanded:""}),e[1]||(e[1]=s("",8))])}}});export{k as __pageData,m as default};
