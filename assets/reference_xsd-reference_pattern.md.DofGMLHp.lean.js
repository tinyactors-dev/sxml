import{C as n,o,c as i,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xs:pattern","description":"","frontmatter":{"title":"xs:pattern"},"headers":[],"relativePath":"reference/xsd-reference/pattern.md","filePath":"reference/xsd-reference/pattern.md"}'),l={name:"reference/xsd-reference/pattern.md"},m=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:string">
      <xs:pattern value="[A-Z]{2}[0-9]{3}"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>AB123</value>",inlineResources:{}},r="<value>Ab123</value>";return(h,e)=>{const s=n("BookExercise");return o(),i("div",null,[e[0]||(e[0]=t("",7)),d(s,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{u as __pageData,m as default};
