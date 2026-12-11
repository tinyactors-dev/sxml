import{C as s,o as r,c as n,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:complexType","description":"","frontmatter":{"title":"xs:complexType"},"headers":[],"relativePath":"reference/xsd-reference/complexType.md","filePath":"reference/xsd-reference/complexType.md"}'),i={name:"reference/xsd-reference/complexType.md"},x=Object.assign(i,{setup(l){const o={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:complexType name="Address"><xs:sequence>
    <xs:element name="city" type="xs:string"/>
  </xs:sequence></xs:complexType>
  <xs:element name="shipTo" type="Address"/>
  <xs:element name="billTo" type="Address"/>
</xs:schema>`,inputXml:"<shipTo><city>Tallinn</city></shipTo>",inlineResources:{}},a="<billTo/>";return(p,e)=>{const d=s("BookExercise");return r(),n("div",null,[e[0]||(e[0]=t("",7)),c(d,{config:o,"alternate-xml":a,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,x as default};
