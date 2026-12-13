import{C as r,o as s,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:openContent","description":"","frontmatter":{"title":"xs:openContent"},"headers":[],"relativePath":"reference/xsd-reference/openContent.md","filePath":"reference/xsd-reference/openContent.md"}'),c={name:"reference/xsd-reference/openContent.md"},x=Object.assign(c,{setup(l){const n={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="order"><xs:complexType>
    <xs:openContent mode="suffix"><xs:any namespace="##other" processContents="skip"/></xs:openContent>
    <xs:sequence><xs:element name="item" type="xs:string"/></xs:sequence>
  </xs:complexType></xs:element>
</xs:schema>`,inputXml:'<order xmlns:e="urn:extra"><item>Tea</item><e:note/></order>',inlineResources:{}},o='<order xmlns:e="urn:extra"><e:note/><item>Tea</item></order>';return(h,e)=>{const a=r("BookExercise");return s(),d("div",null,[e[0]||(e[0]=t("",7)),i(a,{config:n,"alternate-xml":o,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,x as default};
