import{C as s,o,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const l=JSON.parse('{"title":"xs:IDREF","description":"","frontmatter":{"title":"xs:IDREF"},"headers":[],"relativePath":"reference/xsd-reference/IDREF.md","filePath":"reference/xsd-reference/IDREF.md"}'),c={name:"reference/xsd-reference/IDREF.md"},x=Object.assign(c,{setup(h){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="page"><xs:complexType>
    <xs:attribute name="id" type="xs:ID" use="required"/>
    <xs:attribute name="target" type="xs:IDREF" use="required"/>
  </xs:complexType></xs:element>
</xs:schema>`,inputXml:'<page id="p1" target="p1"/>',inlineResources:{}},r='<page id="p1" target="missing"/>';return(p,e)=>{const n=s("BookExercise");return o(),d("div",null,[e[0]||(e[0]=t("",7)),i(n,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",5))])}}});export{l as __pageData,x as default};
