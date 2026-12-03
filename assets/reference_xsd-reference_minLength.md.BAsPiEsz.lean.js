import{C as o,o as r,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:minLength","description":"","frontmatter":{"title":"xs:minLength"},"headers":[],"relativePath":"reference/xsd-reference/minLength.md","filePath":"reference/xsd-reference/minLength.md"}'),l={name:"reference/xsd-reference/minLength.md"},u=Object.assign(l,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:token">
      <xs:minLength value="2"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>  Ada  </value>",inlineResources:{}},n="<value>  A  </value>";return(h,e)=>{const s=o("BookExercise");return r(),d("div",null,[e[0]||(e[0]=t("",7)),i(s,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,u as default};
