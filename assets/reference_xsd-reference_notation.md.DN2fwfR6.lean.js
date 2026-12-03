import{C as r,o as s,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:notation","description":"","frontmatter":{"title":"xs:notation"},"headers":[],"relativePath":"reference/xsd-reference/notation.md","filePath":"reference/xsd-reference/notation.md"}'),c={name:"reference/xsd-reference/notation.md"},u=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:notation name="svg" public="image/svg+xml"/>
  <xs:simpleType name="Format"><xs:restriction base="xs:NOTATION">
    <xs:enumeration value="svg"/>
  </xs:restriction></xs:simpleType>
  <xs:element name="format" type="Format"/>
</xs:schema>`,inputXml:"<format>svg</format>",inlineResources:{}},o="<format>bitmap</format>";return(h,e)=>{const n=r("BookExercise");return s(),d("div",null,[e[0]||(e[0]=t("",7)),i(n,{config:a,"alternate-xml":o,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,u as default};
