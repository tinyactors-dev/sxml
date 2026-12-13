import{C as o,o as r,c as n,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:fractionDigits","description":"","frontmatter":{"title":"xs:fractionDigits"},"headers":[],"relativePath":"reference/xsd-reference/fractionDigits.md","filePath":"reference/xsd-reference/fractionDigits.md"}'),c={name:"reference/xsd-reference/fractionDigits.md"},f=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:decimal">
      <xs:fractionDigits value="2"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>12.500</value>",inlineResources:{}},i="<value>12.501</value>";return(h,e)=>{const s=o("BookExercise");return r(),n("div",null,[e[0]||(e[0]=t("",7)),d(s,{config:a,"alternate-xml":i,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,f as default};
