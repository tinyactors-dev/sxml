import{C as o,o as s,c as i,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:NOTATION","description":"","frontmatter":{"title":"xs:NOTATION"},"headers":[],"relativePath":"reference/xsd-reference/notation-type.md","filePath":"reference/xsd-reference/notation-type.md"}'),c={name:"reference/xsd-reference/notation-type.md"},m=Object.assign(c,{setup(h){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:notation name="svg" public="image/svg+xml"/>
  <xs:notation name="png" public="image/png"/>
  <xs:simpleType name="format"><xs:restriction base="xs:NOTATION">
    <xs:enumeration value="svg"/>
  </xs:restriction></xs:simpleType>
  <xs:element name="format" type="format"/>
</xs:schema>`,inputXml:"<format>svg</format>",inlineResources:{}},r="<format>png</format>";return(f,e)=>{const n=o("BookExercise");return s(),i("div",null,[e[0]||(e[0]=t("",7)),d(n,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",5))])}}});export{p as __pageData,m as default};
