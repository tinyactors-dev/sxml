import{C as s,o as a,c as i,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xs:restriction in xs:complexContent","description":"","frontmatter":{"title":"xs:restriction in xs:complexContent"},"headers":[],"relativePath":"reference/xsd-reference/complex-content-restriction.md","filePath":"reference/xsd-reference/complex-content-restriction.md"}'),l={name:"reference/xsd-reference/complex-content-restriction.md"},h=Object.assign(l,{setup(d){const n={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:complexType name="Items"><xs:sequence>
    <xs:element name="item" type="xs:string" maxOccurs="unbounded"/>
  </xs:sequence></xs:complexType>
  <xs:complexType name="SingleItem"><xs:complexContent>
    <xs:restriction base="Items"><xs:sequence>
      <xs:element name="item" type="xs:string" maxOccurs="1"/>
    </xs:sequence></xs:restriction>
  </xs:complexContent></xs:complexType>
  <xs:element name="order" type="SingleItem"/>
</xs:schema>`,inputXml:"<order><item>Tea</item></order>",inlineResources:{}},r="<order><item>Tea</item><item>Cake</item></order>";return(m,e)=>{const o=s("BookExercise");return a(),i("div",null,[e[0]||(e[0]=t("",7)),c(o,{config:n,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{x as __pageData,h as default};
