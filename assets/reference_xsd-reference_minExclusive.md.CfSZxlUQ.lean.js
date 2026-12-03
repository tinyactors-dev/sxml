import{C as i,o,c as r,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xs:minExclusive","description":"","frontmatter":{"title":"xs:minExclusive"},"headers":[],"relativePath":"reference/xsd-reference/minExclusive.md","filePath":"reference/xsd-reference/minExclusive.md"}'),l={name:"reference/xsd-reference/minExclusive.md"},x=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:decimal">
      <xs:minExclusive value="0"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>0.01</value>",inlineResources:{}},s="<value>0</value>";return(h,e)=>{const n=i("BookExercise");return o(),r("div",null,[e[0]||(e[0]=t("",7)),d(n,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{u as __pageData,x as default};
