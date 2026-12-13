import{C as d,o as s,c,a2 as t,E as r}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:any","description":"","frontmatter":{"title":"xs:any"},"headers":[],"relativePath":"reference/xsd-reference/any.md","filePath":"reference/xsd-reference/any.md"}'),i={name:"reference/xsd-reference/any.md"},u=Object.assign(i,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="extensions"><xs:complexType><xs:sequence>
    <xs:any namespace="urn:plugins" processContents="skip" maxOccurs="unbounded"/>
  </xs:sequence></xs:complexType></xs:element>
</xs:schema>`,inputXml:'<extensions xmlns:p="urn:plugins"><p:chart/></extensions>',inlineResources:{}},o="<extensions><chart/></extensions>";return(h,e)=>{const n=d("BookExercise");return s(),c("div",null,[e[0]||(e[0]=t("",7)),r(n,{config:a,"alternate-xml":o,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,u as default};
