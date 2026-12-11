import{C as n,o as i,c as o,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:restriction","description":"","frontmatter":{"title":"xs:restriction"},"headers":[],"relativePath":"reference/xsd-reference/restriction.md","filePath":"reference/xsd-reference/restriction.md"}'),d={name:"reference/xsd-reference/restriction.md"},u=Object.assign(d,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="percent"><xs:simpleType><xs:restriction base="xs:integer">
    <xs:minInclusive value="0"/>
    <xs:maxInclusive value="100"/>
  </xs:restriction></xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<percent>100</percent>",inlineResources:{}},r="<percent>101</percent>";return(h,e)=>{const s=n("BookExercise");return i(),o("div",null,[e[0]||(e[0]=t("",7)),c(s,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
