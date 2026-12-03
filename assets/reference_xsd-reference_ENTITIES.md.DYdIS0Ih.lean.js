import{C as s,o,c as i,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const T=JSON.parse('{"title":"xs:ENTITIES","description":"","frontmatter":{"title":"xs:ENTITIES"},"headers":[],"relativePath":"reference/xsd-reference/ENTITIES.md","filePath":"reference/xsd-reference/ENTITIES.md"}'),c={name:"reference/xsd-reference/ENTITIES.md"},f=Object.assign(c,{setup(p){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="assets"><xs:complexType>
    <xs:attribute name="entities" type="xs:ENTITIES" use="required"/>
  </xs:complexType></xs:element>
</xs:schema>`,inputXml:`<!DOCTYPE assets [
  <!NOTATION png SYSTEM "image/png">
  <!ENTITY logo SYSTEM "logo.png" NDATA png>
  <!ENTITY icon SYSTEM "icon.png" NDATA png>
]>
<assets entities="logo icon"/>`,inlineResources:{}},n=`<!DOCTYPE assets [
  <!NOTATION png SYSTEM "image/png">
  <!ENTITY logo SYSTEM "logo.png" NDATA png>
  <!ENTITY icon SYSTEM "icon.png" NDATA png>
]>
<assets entities="logo missing"/>`;return(l,e)=>{const r=s("BookExercise");return o(),i("div",null,[e[0]||(e[0]=t("",7)),d(r,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",5))])}}});export{T as __pageData,f as default};
