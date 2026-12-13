import{C as n,o as i,c as o,a2 as t,E as l}from"./chunks/framework.BQHtOixh.js";const h=JSON.parse('{"title":"xs:attributeGroup in xs:simpleContent","description":"","frontmatter":{"title":"xs:attributeGroup in xs:simpleContent"},"headers":[],"relativePath":"reference/xsd-reference/simple-content-attribute-group.md","filePath":"reference/xsd-reference/simple-content-attribute-group.md"}'),d={name:"reference/xsd-reference/simple-content-attribute-group.md"},m=Object.assign(d,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:attributeGroup name="Units">
    <xs:attribute name="unit" type="xs:string" use="required"/>
  </xs:attributeGroup>
  <xs:element name="weight"><xs:complexType><xs:simpleContent>
    <xs:extension base="xs:decimal"><xs:attributeGroup ref="Units"/></xs:extension>
  </xs:simpleContent></xs:complexType></xs:element>
</xs:schema>`,inputXml:'<weight unit="kg">12</weight>',inlineResources:{}},s="<weight>12</weight>";return(p,e)=>{const r=n("BookExercise");return i(),o("div",null,[e[0]||(e[0]=t("",7)),l(r,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{h as __pageData,m as default};
