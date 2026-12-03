import{C as r,o as n,c,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xs:selector","description":"","frontmatter":{"title":"xs:selector"},"headers":[],"relativePath":"reference/xsd-reference/selector.md","filePath":"reference/xsd-reference/selector.md"}'),i={name:"reference/xsd-reference/selector.md"},p=Object.assign(i,{setup(l){const s={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="items"><xs:complexType><xs:choice maxOccurs="unbounded">
    <xs:element name="entry"><xs:complexType><xs:attribute name="code" type="xs:string"/></xs:complexType></xs:element>
    <xs:element name="aside"><xs:complexType><xs:attribute name="code" type="xs:string"/></xs:complexType></xs:element>
  </xs:choice></xs:complexType>
    <xs:unique name="entryCodes"><xs:selector xpath="entry"/><xs:field xpath="@code"/></xs:unique>
  </xs:element>
</xs:schema>`,inputXml:'<items><entry code="a"/><aside code="a"/></items>',inlineResources:{}},a='<items><entry code="a"/><entry code="a"/></items>';return(h,e)=>{const o=r("BookExercise");return n(),c("div",null,[e[0]||(e[0]=t("",7)),d(o,{config:s,"alternate-xml":a,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{x as __pageData,p as default};
