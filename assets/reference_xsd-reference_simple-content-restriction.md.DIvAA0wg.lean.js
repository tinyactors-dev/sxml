import{C as i,o as r,c as o,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const h=JSON.parse('{"title":"xs:restriction in xs:simpleContent","description":"","frontmatter":{"title":"xs:restriction in xs:simpleContent"},"headers":[],"relativePath":"reference/xsd-reference/simple-content-restriction.md","filePath":"reference/xsd-reference/simple-content-restriction.md"}'),l={name:"reference/xsd-reference/simple-content-restriction.md"},x=Object.assign(l,{setup(d){const n={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:complexType name="Measurement"><xs:simpleContent>
    <xs:extension base="xs:integer">
      <xs:attribute name="unit" type="xs:string"/>
    </xs:extension>
  </xs:simpleContent></xs:complexType>
  <xs:complexType name="Count"><xs:simpleContent>
    <xs:restriction base="Measurement">
      <xs:minInclusive value="0"/>
    </xs:restriction>
  </xs:simpleContent></xs:complexType>
  <xs:element name="count" type="Count"/>
</xs:schema>`,inputXml:'<count unit="items">3</count>',inlineResources:{}},s='<count unit="items">-1</count>';return(m,e)=>{const a=i("BookExercise");return r(),o("div",null,[e[0]||(e[0]=t("",7)),c(a,{config:n,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{h as __pageData,x as default};
