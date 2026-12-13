import{C as r,o as n,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:field","description":"","frontmatter":{"title":"xs:field"},"headers":[],"relativePath":"reference/xsd-reference/field.md","filePath":"reference/xsd-reference/field.md"}'),l={name:"reference/xsd-reference/field.md"},p=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="routes"><xs:complexType><xs:sequence>
    <xs:element name="route" maxOccurs="unbounded"><xs:complexType>
      <xs:attribute name="from" type="xs:string"/>
      <xs:attribute name="to" type="xs:string"/>
    </xs:complexType></xs:element>
  </xs:sequence></xs:complexType>
    <xs:key name="routeIds"><xs:selector xpath="route"/><xs:field xpath="@from"/><xs:field xpath="@to"/></xs:key>
  </xs:element>
</xs:schema>`,inputXml:'<routes><route from="a" to="b"/><route from="a" to="c"/></routes>',inlineResources:{}},o='<routes><route from="a" to="b"/><route from="a" to="b"/></routes>';return(h,e)=>{const s=r("BookExercise");return n(),d("div",null,[e[0]||(e[0]=t("",7)),i(s,{config:a,"alternate-xml":o,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,p as default};
