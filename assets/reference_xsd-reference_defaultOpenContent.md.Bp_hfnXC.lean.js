import{C as r,o as s,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:defaultOpenContent","description":"","frontmatter":{"title":"xs:defaultOpenContent"},"headers":[],"relativePath":"reference/xsd-reference/defaultOpenContent.md","filePath":"reference/xsd-reference/defaultOpenContent.md"}'),l={name:"reference/xsd-reference/defaultOpenContent.md"},u=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:defaultOpenContent mode="suffix">
    <xs:any namespace="urn:extras" processContents="skip"/>
  </xs:defaultOpenContent>
  <xs:element name="order"><xs:complexType><xs:sequence>
    <xs:element name="item" type="xs:string"/>
  </xs:sequence></xs:complexType></xs:element>
</xs:schema>`,inputXml:'<order xmlns:e="urn:extras"><item>Tea</item><e:gift/></order>',inlineResources:{}},n='<order xmlns:e="urn:extras"><e:gift/><item>Tea</item></order>';return(p,e)=>{const o=r("BookExercise");return s(),d("div",null,[e[0]||(e[0]=t("",7)),i(o,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
