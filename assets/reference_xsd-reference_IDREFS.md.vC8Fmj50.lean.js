import{C as s,o,c as i,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const f=JSON.parse('{"title":"xs:IDREFS","description":"","frontmatter":{"title":"xs:IDREFS"},"headers":[],"relativePath":"reference/xsd-reference/IDREFS.md","filePath":"reference/xsd-reference/IDREFS.md"}'),c={name:"reference/xsd-reference/IDREFS.md"},x=Object.assign(c,{setup(p){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="pages"><xs:complexType><xs:sequence>
    <xs:element name="page" maxOccurs="unbounded"><xs:complexType>
      <xs:attribute name="id" type="xs:ID" use="required"/>
    </xs:complexType></xs:element>
  </xs:sequence><xs:attribute name="targets" type="xs:IDREFS" use="required"/>
  </xs:complexType></xs:element>
</xs:schema>`,inputXml:'<pages targets="p1 p2"><page id="p1"/><page id="p2"/></pages>',inlineResources:{}},r='<pages targets="p1 missing"><page id="p1"/><page id="p2"/></pages>';return(h,e)=>{const n=s("BookExercise");return o(),i("div",null,[e[0]||(e[0]=t("",7)),d(n,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",5))])}}});export{f as __pageData,x as default};
