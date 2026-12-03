import{C as r,o,c as i,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xs:alternative","description":"","frontmatter":{"title":"xs:alternative"},"headers":[],"relativePath":"reference/xsd-reference/alternative.md","filePath":"reference/xsd-reference/alternative.md"}'),l={name:"reference/xsd-reference/alternative.md"},m=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:complexType name="Number"><xs:simpleContent><xs:extension base="xs:integer">
    <xs:attribute name="kind" type="xs:string"/>
  </xs:extension></xs:simpleContent></xs:complexType>
  <xs:complexType name="Text"><xs:simpleContent><xs:extension base="xs:string">
    <xs:attribute name="kind" type="xs:string"/>
  </xs:extension></xs:simpleContent></xs:complexType>
  <xs:element name="value">
    <xs:alternative test="@kind = 'number'" type="Number"/>
    <xs:alternative type="Text"/>
  </xs:element>
</xs:schema>`,inputXml:'<value kind="number">7</value>',inlineResources:{}},n='<value kind="number">seven</value>';return(h,e)=>{const s=r("BookExercise");return o(),i("div",null,[e[0]||(e[0]=t("",7)),d(s,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{x as __pageData,m as default};
