import{C as o,o as r,c as d,a2 as t,E as n}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:totalDigits","description":"","frontmatter":{"title":"xs:totalDigits"},"headers":[],"relativePath":"reference/xsd-reference/totalDigits.md","filePath":"reference/xsd-reference/totalDigits.md"}'),l={name:"reference/xsd-reference/totalDigits.md"},u=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:decimal">
      <xs:totalDigits value="3"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>12.300</value>",inlineResources:{}},s="<value>12.34</value>";return(h,e)=>{const i=o("BookExercise");return r(),d("div",null,[e[0]||(e[0]=t("",7)),n(i,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
