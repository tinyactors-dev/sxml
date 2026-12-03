import{C as n,o as l,c as h,a2 as e,E as d}from"./chunks/framework.BQHtOixh.js";const k=JSON.parse('{"title":"xs:include","description":"","frontmatter":{"title":"xs:include"},"headers":[],"relativePath":"reference/xsd-reference/include.md","filePath":"reference/xsd-reference/include.md"}'),r={name:"reference/xsd-reference/include.md"},u=Object.assign(r,{setup(p){const t={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:include schemaLocation="types.xsd"/>
  <xs:element name="sku" type="Sku"/>
</xs:schema>`,inputXml:"<sku>A10</sku>",inlineResources:{"types.xsd":`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Sku"><xs:restriction base="xs:string">
    <xs:length value="3"/>
  </xs:restriction></xs:simpleType>
</xs:schema>`}},a="<sku>A1</sku>";return(o,s)=>{const i=n("BookExercise");return l(),h("div",null,[s[0]||(s[0]=e("",7)),d(i,{config:t,"alternate-xml":a,expanded:""}),s[1]||(s[1]=e("",8))])}}});export{k as __pageData,u as default};
