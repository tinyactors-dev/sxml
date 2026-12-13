import{C as n,o as r,c as s,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:choice","description":"","frontmatter":{"title":"xs:choice"},"headers":[],"relativePath":"reference/xsd-reference/choice.md","filePath":"reference/xsd-reference/choice.md"}'),i={name:"reference/xsd-reference/choice.md"},u=Object.assign(i,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="contact"><xs:complexType><xs:choice>
    <xs:element name="email" type="xs:string"/>
    <xs:element name="phone" type="xs:string"/>
  </xs:choice></xs:complexType></xs:element>
</xs:schema>`,inputXml:"<contact><email>team@example.org</email></contact>",inlineResources:{}},o="<contact><email>team@example.org</email><phone>5550100</phone></contact>";return(h,e)=>{const c=n("BookExercise");return r(),s("div",null,[e[0]||(e[0]=t("",7)),d(c,{config:a,"alternate-xml":o,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,u as default};
