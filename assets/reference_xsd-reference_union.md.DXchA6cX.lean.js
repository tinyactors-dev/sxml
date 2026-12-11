import{C as o,o as r,c as i,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:union","description":"","frontmatter":{"title":"xs:union"},"headers":[],"relativePath":"reference/xsd-reference/union.md","filePath":"reference/xsd-reference/union.md"}'),l={name:"reference/xsd-reference/union.md"},u=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Unknown"><xs:restriction base="xs:string">
    <xs:enumeration value="unknown"/>
  </xs:restriction></xs:simpleType>
  <xs:element name="estimate"><xs:simpleType>
    <xs:union memberTypes="xs:decimal Unknown"/>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<estimate>12.5</estimate>",inlineResources:{}},n="<estimate>unsure</estimate>";return(m,e)=>{const s=o("BookExercise");return r(),i("div",null,[e[0]||(e[0]=t("",7)),d(s,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,u as default};
