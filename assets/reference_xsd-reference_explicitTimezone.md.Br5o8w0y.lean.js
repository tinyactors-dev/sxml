import{C as r,o as s,c as d,a2 as t,E as n}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:explicitTimezone","description":"","frontmatter":{"title":"xs:explicitTimezone"},"headers":[],"relativePath":"reference/xsd-reference/explicitTimezone.md","filePath":"reference/xsd-reference/explicitTimezone.md"}'),c={name:"reference/xsd-reference/explicitTimezone.md"},x=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:date">
      <xs:explicitTimezone value="required"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>2026-11-30Z</value>",inlineResources:{}},o="<value>2026-11-30</value>";return(p,e)=>{const i=r("BookExercise");return s(),d("div",null,[e[0]||(e[0]=t("",7)),n(i,{config:a,"alternate-xml":o,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,x as default};
