import{C as o,o as r,c as i,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:unique","description":"","frontmatter":{"title":"xs:unique"},"headers":[],"relativePath":"reference/xsd-reference/unique.md","filePath":"reference/xsd-reference/unique.md"}'),c={name:"reference/xsd-reference/unique.md"},p=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="items"><xs:complexType><xs:sequence>
    <xs:element name="item" maxOccurs="unbounded"><xs:complexType>
      <xs:attribute name="code" type="xs:string"/>
    </xs:complexType></xs:element>
  </xs:sequence></xs:complexType>
    <xs:unique name="codes"><xs:selector xpath="item"/><xs:field xpath="@code"/></xs:unique>
  </xs:element>
</xs:schema>`,inputXml:'<items><item code="a"/><item/><item code="b"/></items>',inlineResources:{}},s='<items><item code="a"/><item/><item code="a"/></items>';return(u,e)=>{const n=o("BookExercise");return r(),i("div",null,[e[0]||(e[0]=t("",7)),d(n,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,p as default};
