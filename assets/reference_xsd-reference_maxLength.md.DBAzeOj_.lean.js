import{C as s,o as r,c as d,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const x=JSON.parse('{"title":"xs:maxLength","description":"","frontmatter":{"title":"xs:maxLength"},"headers":[],"relativePath":"reference/xsd-reference/maxLength.md","filePath":"reference/xsd-reference/maxLength.md"}'),h={name:"reference/xsd-reference/maxLength.md"},p=Object.assign(h,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="value"><xs:simpleType>
    <xs:restriction base="xs:hexBinary">
      <xs:maxLength value="2"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<value>0AFF</value>",inlineResources:{}},n="<value>0AFF01</value>";return(c,e)=>{const o=s("BookExercise");return r(),d("div",null,[e[0]||(e[0]=t("",7)),i(o,{config:a,"alternate-xml":n,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{x as __pageData,p as default};
