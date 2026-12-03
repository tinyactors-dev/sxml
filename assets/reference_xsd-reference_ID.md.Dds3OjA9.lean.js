import{C as s,o as i,c as d,a2 as t,E as o}from"./chunks/framework.BQHtOixh.js";const f=JSON.parse('{"title":"xs:ID","description":"","frontmatter":{"title":"xs:ID"},"headers":[],"relativePath":"reference/xsd-reference/ID.md","filePath":"reference/xsd-reference/ID.md"}'),c={name:"reference/xsd-reference/ID.md"},m=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="items"><xs:complexType><xs:sequence>
    <xs:element name="item" maxOccurs="unbounded"><xs:complexType>
      <xs:attribute name="id" type="xs:ID" use="required"/>
    </xs:complexType></xs:element>
  </xs:sequence></xs:complexType></xs:element>
</xs:schema>`,inputXml:'<items><item id="a"/><item id="b"/></items>',inlineResources:{}},r='<items><item id="a"/><item id="a"/></items>';return(h,e)=>{const n=s("BookExercise");return i(),d("div",null,[e[0]||(e[0]=t("",7)),o(n,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",5))])}}});export{f as __pageData,m as default};
