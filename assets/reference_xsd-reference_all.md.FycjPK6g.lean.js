import{C as o,o as d,c as l,a2 as t,E as n}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:all","description":"","frontmatter":{"title":"xs:all"},"headers":[],"relativePath":"reference/xsd-reference/all.md","filePath":"reference/xsd-reference/all.md"}'),c={name:"reference/xsd-reference/all.md"},u=Object.assign(c,{setup(i){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="address"><xs:complexType><xs:all>
    <xs:element name="city" type="xs:string"/>
    <xs:element name="postalCode" type="xs:string"/>
  </xs:all></xs:complexType></xs:element>
</xs:schema>`,inputXml:"<address><postalCode>10111</postalCode><city>Tallinn</city></address>",inlineResources:{}},s="<address><city>Tallinn</city><postalCode>10111</postalCode><city>Tartu</city></address>";return(h,e)=>{const r=o("BookExercise");return d(),l("div",null,[e[0]||(e[0]=t("",7)),n(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
