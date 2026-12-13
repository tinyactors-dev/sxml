import{C as s,o,c as i,a2 as t,E as l}from"./chunks/framework.BQHtOixh.js";const p=JSON.parse('{"title":"xs:enumeration","description":"","frontmatter":{"title":"xs:enumeration"},"headers":[],"relativePath":"reference/xsd-reference/enumeration.md","filePath":"reference/xsd-reference/enumeration.md"}'),d={name:"reference/xsd-reference/enumeration.md"},u=Object.assign(d,{setup(c){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:integer">
      <xs:enumeration value="7"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>007</value>",inlineResources:{}},n="<value>008</value>";return(h,e)=>{const r=s("BookExercise");return o(),i("div",null,[e[0]||(e[0]=t("",7)),l(r,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{p as __pageData,u as default};
