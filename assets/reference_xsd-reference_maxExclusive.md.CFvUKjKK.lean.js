import{C as o,o as d,c as n,a2 as t,E as l}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xs:maxExclusive","description":"","frontmatter":{"title":"xs:maxExclusive"},"headers":[],"relativePath":"reference/xsd-reference/maxExclusive.md","filePath":"reference/xsd-reference/maxExclusive.md"}'),i={name:"reference/xsd-reference/maxExclusive.md"},m=Object.assign(i,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:date">
      <xs:maxExclusive value="2027-01-01"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>2026-12-31</value>",inlineResources:{}},s="<value>2027-01-01</value>";return(h,e)=>{const r=o("BookExercise");return d(),n("div",null,[e[0]||(e[0]=t("",7)),l(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{u as __pageData,m as default};
