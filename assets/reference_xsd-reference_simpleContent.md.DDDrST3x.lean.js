import{C as s,o,c as i,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:simpleContent","description":"","frontmatter":{"title":"xs:simpleContent"},"headers":[],"relativePath":"reference/xsd-reference/simpleContent.md","filePath":"reference/xsd-reference/simpleContent.md"}'),l={name:"reference/xsd-reference/simpleContent.md"},u=Object.assign(l,{setup(d){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="price"><xs:complexType><xs:simpleContent>
    <xs:extension base="xs:decimal">
      <xs:attribute name="currency" type="xs:string" use="required"/>
    </xs:extension>
  </xs:simpleContent></xs:complexType></xs:element>
</xs:schema>`,inputXml:'<price currency="EUR">12.50</price>',inlineResources:{}},n='<price currency="EUR"><amount>12.50</amount></price>';return(p,e)=>{const r=s("BookExercise");return o(),i("div",null,[e[0]||(e[0]=t("",7)),c(r,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
