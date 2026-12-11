import{C as n,o,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:assert","description":"","frontmatter":{"title":"xs:assert"},"headers":[],"relativePath":"reference/xsd-reference/assert.md","filePath":"reference/xsd-reference/assert.md"}'),c={name:"reference/xsd-reference/assert.md"},u=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="range">
    <xs:complexType>
      <xs:attribute name="start" type="xs:integer" use="required"/>
      <xs:attribute name="end" type="xs:integer" use="required"/>
      <xs:assert test="@start le @end"/>
    </xs:complexType>
  </xs:element>
</xs:schema>`,inputXml:'<range start="2" end="5"/>',inlineResources:{}},s='<range start="5" end="2"/>';return(h,e)=>{const r=n("BookExercise");return o(),d("div",null,[e[0]||(e[0]=t("",7)),i(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
