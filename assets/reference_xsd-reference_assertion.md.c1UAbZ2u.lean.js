import{C as o,o as n,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:assertion","description":"","frontmatter":{"title":"xs:assertion"},"headers":[],"relativePath":"reference/xsd-reference/assertion.md","filePath":"reference/xsd-reference/assertion.md"}'),c={name:"reference/xsd-reference/assertion.md"},u=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType><xs:restriction base="xs:integer">
    <xs:assertion test="$value mod 5 = 0"/>
  </xs:restriction></xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>15</value>",inlineResources:{}},s="<value>16</value>";return(h,e)=>{const r=o("BookExercise");return n(),d("div",null,[e[0]||(e[0]=t("",7)),i(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
