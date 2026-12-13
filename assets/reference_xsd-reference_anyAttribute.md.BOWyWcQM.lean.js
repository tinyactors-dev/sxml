import{C as s,o as d,c as n,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xs:anyAttribute","description":"","frontmatter":{"title":"xs:anyAttribute"},"headers":[],"relativePath":"reference/xsd-reference/anyAttribute.md","filePath":"reference/xsd-reference/anyAttribute.md"}'),c={name:"reference/xsd-reference/anyAttribute.md"},m=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="item"><xs:complexType>
    <xs:anyAttribute namespace="urn:plugins" processContents="skip"/>
  </xs:complexType></xs:element>
</xs:schema>`,inputXml:'<item xmlns:p="urn:plugins" p:color="blue"/>',inlineResources:{}},r='<item color="blue"/>';return(h,e)=>{const o=s("BookExercise");return d(),n("div",null,[e[0]||(e[0]=t("",7)),i(o,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{u as __pageData,m as default};
