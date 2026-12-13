import{C as a,o as i,c as r,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:extension in xs:complexContent","description":"","frontmatter":{"title":"xs:extension in xs:complexContent"},"headers":[],"relativePath":"reference/xsd-reference/complex-content-extension.md","filePath":"reference/xsd-reference/complex-content-extension.md"}'),d={name:"reference/xsd-reference/complex-content-extension.md"},h=Object.assign(d,{setup(l){const n={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:complexType name="Item"><xs:sequence>
    <xs:element name="code" type="xs:string"/>
  </xs:sequence></xs:complexType>
  <xs:complexType name="PricedItem"><xs:complexContent>
    <xs:extension base="Item"><xs:sequence>
      <xs:element name="price" type="xs:decimal"/>
    </xs:sequence></xs:extension>
  </xs:complexContent></xs:complexType>
  <xs:element name="item" type="PricedItem"/>
</xs:schema>`,inputXml:"<item><code>A1</code><price>4.50</price></item>",inlineResources:{}},o="<item><price>4.50</price><code>A1</code></item>";return(x,e)=>{const s=a("BookExercise");return i(),r("div",null,[e[0]||(e[0]=t("",7)),c(s,{config:n,"alternate-xml":o,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,h as default};
