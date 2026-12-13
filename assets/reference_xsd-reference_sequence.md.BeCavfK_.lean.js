import{C as o,o as s,c,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:sequence","description":"","frontmatter":{"title":"xs:sequence"},"headers":[],"relativePath":"reference/xsd-reference/sequence.md","filePath":"reference/xsd-reference/sequence.md"}'),i={name:"reference/xsd-reference/sequence.md"},p=Object.assign(i,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="order">
    <xs:complexType>
      <xs:sequence>
        <xs:element name="item" type="xs:string"/>
        <xs:element name="quantity" type="xs:positiveInteger"/>
      </xs:sequence>
    </xs:complexType>
  </xs:element>
</xs:schema>`,inputXml:`<order>
  <item>Tea</item>
  <quantity>2</quantity>
</order>`,inlineResources:{}},n=`<order>
  <quantity>2</quantity>
  <item>Tea</item>
</order>`;return(u,e)=>{const r=o("BookExercise");return s(),c("div",null,[e[0]||(e[0]=t("",7)),d(r,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,p as default};
