import{C as s,o,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const f=JSON.parse('{"title":"xs:ENTITY","description":"","frontmatter":{"title":"xs:ENTITY"},"headers":[],"relativePath":"reference/xsd-reference/ENTITY.md","filePath":"reference/xsd-reference/ENTITY.md"}'),c={name:"reference/xsd-reference/ENTITY.md"},T=Object.assign(c,{setup(h){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="asset"><xs:complexType>
    <xs:attribute name="entity" type="xs:ENTITY" use="required"/>
  </xs:complexType></xs:element>
</xs:schema>`,inputXml:`<!DOCTYPE asset [
  <!NOTATION png SYSTEM "image/png">
  <!ENTITY logo SYSTEM "logo.png" NDATA png>
]>
<asset entity="logo"/>`,inlineResources:{}},r=`<!DOCTYPE asset [
  <!NOTATION png SYSTEM "image/png">
  <!ENTITY logo SYSTEM "logo.png" NDATA png>
]>
<asset entity="missing"/>`;return(l,e)=>{const n=s("BookExercise");return o(),d("div",null,[e[0]||(e[0]=t("",7)),i(n,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",5))])}}});export{f as __pageData,T as default};
