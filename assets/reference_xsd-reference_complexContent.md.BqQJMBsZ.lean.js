import{C as r,o as s,c,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:complexContent","description":"","frontmatter":{"title":"xs:complexContent"},"headers":[],"relativePath":"reference/xsd-reference/complexContent.md","filePath":"reference/xsd-reference/complexContent.md"}'),i={name:"reference/xsd-reference/complexContent.md"},x=Object.assign(i,{setup(l){const n={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:complexType name="Record"><xs:sequence>
    <xs:element name="id" type="xs:string"/>
  </xs:sequence></xs:complexType>
  <xs:complexType name="NamedRecord"><xs:complexContent>
    <xs:extension base="Record"><xs:sequence>
      <xs:element name="name" type="xs:string"/>
    </xs:sequence></xs:extension>
  </xs:complexContent></xs:complexType>
  <xs:element name="record" type="NamedRecord"/>
</xs:schema>`,inputXml:"<record><id>a</id><name>Ada</name></record>",inlineResources:{}},a="<record><name>Ada</name></record>";return(m,e)=>{const o=r("BookExercise");return s(),c("div",null,[e[0]||(e[0]=t("",7)),d(o,{config:n,"alternate-xml":a,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,x as default};
