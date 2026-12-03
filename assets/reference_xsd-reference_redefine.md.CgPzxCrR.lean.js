import{C as n,o as r,c as h,a2 as s,E as l}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:redefine","description":"","frontmatter":{"title":"xs:redefine"},"headers":[],"relativePath":"reference/xsd-reference/redefine.md","filePath":"reference/xsd-reference/redefine.md"}'),d={name:"reference/xsd-reference/redefine.md"},k=Object.assign(d,{setup(o){const t={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:redefine schemaLocation="types.xsd">
    <xs:simpleType name="Score"><xs:restriction base="Score">
      <xs:minInclusive value="10"/>
    </xs:restriction></xs:simpleType>
  </xs:redefine>
  <xs:element name="score" type="Score"/>
</xs:schema>`,inputXml:"<score>10</score>",inlineResources:{"types.xsd":`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:simpleType name="Score"><xs:restriction base="xs:integer"/></xs:simpleType>
</xs:schema>`}},a="<score>9</score>";return(p,e)=>{const i=n("BookExercise");return r(),h("div",null,[e[0]||(e[0]=s("",7)),l(i,{config:t,"alternate-xml":a,expanded:""}),e[1]||(e[1]=s("",8))])}}});export{m as __pageData,k as default};
