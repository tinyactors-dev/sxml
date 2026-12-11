import{C as r,o,c as d,a2 as t,E as l}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xs:length","description":"","frontmatter":{"title":"xs:length"},"headers":[],"relativePath":"reference/xsd-reference/length.md","filePath":"reference/xsd-reference/length.md"}'),i={name:"reference/xsd-reference/length.md"},m=Object.assign(i,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:string">
      <xs:length value="3"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>A10</value>",inlineResources:{}},s="<value>A1</value>";return(h,e)=>{const n=r("BookExercise");return o(),d("div",null,[e[0]||(e[0]=t("",7)),l(n,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{u as __pageData,m as default};
