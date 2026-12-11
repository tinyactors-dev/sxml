import{C as s,o as i,c as o,a2 as t,E as d}from"./chunks/framework.BQHtOixh.js";const f=JSON.parse('{"title":"xs:normalizedString","description":"","frontmatter":{"title":"xs:normalizedString"},"headers":[],"relativePath":"reference/xsd-reference/normalizedString.md","filePath":"reference/xsd-reference/normalizedString.md"}'),c={name:"reference/xsd-reference/normalizedString.md"},m=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="label"><xs:simpleType>
    <xs:restriction base="xs:normalizedString">
      <xs:enumeration value="Tea  Shop"/>
    </xs:restriction>
  </xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<label>Tea&#x9; Shop</label>",inlineResources:{}},r="<label>Tea Shop</label>";return(h,e)=>{const n=s("BookExercise");return i(),o("div",null,[e[0]||(e[0]=t("",7)),d(n,{config:a,"alternate-xml":r,expanded:""}),e[1]||(e[1]=t("",5))])}}});export{f as __pageData,m as default};
