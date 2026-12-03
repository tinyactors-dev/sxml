import{C as o,o as n,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xs:key","description":"","frontmatter":{"title":"xs:key"},"headers":[],"relativePath":"reference/xsd-reference/key.md","filePath":"reference/xsd-reference/key.md"}'),c={name:"reference/xsd-reference/key.md"},p=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="items"><xs:complexType><xs:sequence>
    <xs:element name="item" maxOccurs="unbounded"><xs:complexType>
      <xs:attribute name="id" type="xs:string"/>
    </xs:complexType></xs:element>
  </xs:sequence></xs:complexType>
    <xs:key name="itemIds"><xs:selector xpath="item"/><xs:field xpath="@id"/></xs:key>
  </xs:element>
</xs:schema>`,inputXml:'<items><item id="a"/><item id="b"/></items>',inlineResources:{}},s='<items><item id="a"/><item/></items>';return(m,e)=>{const r=o("BookExercise");return n(),d("div",null,[e[0]||(e[0]=t("",7)),i(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{x as __pageData,p as default};
