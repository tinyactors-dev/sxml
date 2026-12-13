import{C as n,o as r,c as o,a2 as s,E as h}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:import","description":"","frontmatter":{"title":"xs:import"},"headers":[],"relativePath":"reference/xsd-reference/import.md","filePath":"reference/xsd-reference/import.md"}'),l={name:"reference/xsd-reference/import.md"},k=Object.assign(l,{setup(d){const t={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:m="urn:money">
  <xs:import namespace="urn:money" schemaLocation="money.xsd"/>
  <xs:element name="price" type="m:Amount"/>
</xs:schema>`,inputXml:"<price>12.50</price>",inlineResources:{"money.xsd":`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema" targetNamespace="urn:money">
  <xs:simpleType name="Amount"><xs:restriction base="xs:decimal"/></xs:simpleType>
</xs:schema>`}},a="<price>free</price>";return(p,e)=>{const i=n("BookExercise");return r(),o("div",null,[e[0]||(e[0]=s("",7)),h(i,{config:t,"alternate-xml":a,expanded:""}),e[1]||(e[1]=s("",8))])}}});export{m as __pageData,k as default};
