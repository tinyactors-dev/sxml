import{C as s,o as i,c as n,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:attributeGroup","description":"","frontmatter":{"title":"xs:attributeGroup"},"headers":[],"relativePath":"reference/xsd-reference/attributeGroup.md","filePath":"reference/xsd-reference/attributeGroup.md"}'),c={name:"reference/xsd-reference/attributeGroup.md"},m=Object.assign(c,{setup(u){const r={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:attributeGroup name="Versioned">
    <xs:attribute name="revision" type="xs:positiveInteger" use="required"/>
  </xs:attributeGroup>
  <xs:element name="draft"><xs:complexType><xs:attributeGroup ref="Versioned"/></xs:complexType></xs:element>
  <xs:element name="release"><xs:complexType><xs:attributeGroup ref="Versioned"/></xs:complexType></xs:element>
</xs:schema>`,inputXml:'<draft revision="1"/>',inlineResources:{}},a='<release revision="0"/>';return(l,e)=>{const o=s("BookExercise");return i(),n("div",null,[e[0]||(e[0]=t("",7)),d(o,{config:r,"alternate-xml":a,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,m as default};
