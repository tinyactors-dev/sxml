import{C as n,o as i,c as o,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:simpleType","description":"","frontmatter":{"title":"xs:simpleType"},"headers":[],"relativePath":"reference/xsd-reference/simpleType.md","filePath":"reference/xsd-reference/simpleType.md"}'),l={name:"reference/xsd-reference/simpleType.md"},u=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Status"><xs:restriction base="xs:string">
    <xs:enumeration value="draft"/>
    <xs:enumeration value="published"/>
  </xs:restriction></xs:simpleType>
  <xs:element name="status" type="Status"/>
</xs:schema>`,inputXml:"<status>draft</status>",inlineResources:{}},s="<status>pending</status>";return(p,e)=>{const r=n("BookExercise");return i(),o("div",null,[e[0]||(e[0]=t("",7)),d(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
