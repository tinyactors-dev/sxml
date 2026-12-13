import{C as i,o,c as r,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:extension in xs:simpleContent","description":"","frontmatter":{"title":"xs:extension in xs:simpleContent"},"headers":[],"relativePath":"reference/xsd-reference/simple-content-extension.md","filePath":"reference/xsd-reference/simple-content-extension.md"}'),l={name:"reference/xsd-reference/simple-content-extension.md"},p=Object.assign(l,{setup(c){const n={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="weight"><xs:complexType><xs:simpleContent>
    <xs:extension base="xs:decimal">
      <xs:attribute name="unit" type="xs:string" use="required"/>
    </xs:extension>
  </xs:simpleContent></xs:complexType></xs:element>
</xs:schema>`,inputXml:'<weight unit="kg">5.25</weight>',inlineResources:{}},a='<weight unit="kg">heavy</weight>';return(h,e)=>{const s=i("BookExercise");return o(),r("div",null,[e[0]||(e[0]=t("",7)),d(s,{config:n,"alternate-xml":a,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,p as default};
