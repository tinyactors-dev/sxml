import{C as i,o,c as r,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:minInclusive","description":"","frontmatter":{"title":"xs:minInclusive"},"headers":[],"relativePath":"reference/xsd-reference/minInclusive.md","filePath":"reference/xsd-reference/minInclusive.md"}'),l={name:"reference/xsd-reference/minInclusive.md"},p=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:integer">
      <xs:minInclusive value="0"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>0</value>",inlineResources:{}},n="<value>-1</value>";return(h,e)=>{const s=i("BookExercise");return o(),r("div",null,[e[0]||(e[0]=t("",7)),d(s,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,p as default};
