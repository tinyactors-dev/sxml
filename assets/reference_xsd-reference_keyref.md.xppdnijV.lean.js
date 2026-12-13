import{C as o,o as n,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xs:keyref","description":"","frontmatter":{"title":"xs:keyref"},"headers":[],"relativePath":"reference/xsd-reference/keyref.md","filePath":"reference/xsd-reference/keyref.md"}'),c={name:"reference/xsd-reference/keyref.md"},p=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="catalog"><xs:complexType><xs:sequence>
    <xs:element name="item"><xs:complexType><xs:attribute name="id" type="xs:string"/></xs:complexType></xs:element>
    <xs:element name="use"><xs:complexType><xs:attribute name="target" type="xs:string"/></xs:complexType></xs:element>
  </xs:sequence></xs:complexType>
    <xs:key name="itemIds"><xs:selector xpath="item"/><xs:field xpath="@id"/></xs:key>
    <xs:keyref name="targets" refer="itemIds"><xs:selector xpath="use"/><xs:field xpath="@target"/></xs:keyref>
  </xs:element>
</xs:schema>`,inputXml:'<catalog><item id="a"/><use target="a"/></catalog>',inlineResources:{}},s='<catalog><item id="a"/><use target="b"/></catalog>';return(h,e)=>{const r=o("BookExercise");return n(),d("div",null,[e[0]||(e[0]=t("",7)),i(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{x as __pageData,p as default};
