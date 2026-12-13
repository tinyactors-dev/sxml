import{C as r,o,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:maxInclusive","description":"","frontmatter":{"title":"xs:maxInclusive"},"headers":[],"relativePath":"reference/xsd-reference/maxInclusive.md","filePath":"reference/xsd-reference/maxInclusive.md"}'),l={name:"reference/xsd-reference/maxInclusive.md"},p=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:decimal">
      <xs:maxInclusive value="5.00"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>5.00</value>",inlineResources:{}},s="<value>5.01</value>";return(h,e)=>{const n=r("BookExercise");return o(),d("div",null,[e[0]||(e[0]=t("",7)),i(n,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,p as default};
