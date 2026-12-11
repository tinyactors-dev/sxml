import{C as r,o as n,c as d,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:whiteSpace","description":"","frontmatter":{"title":"xs:whiteSpace"},"headers":[],"relativePath":"reference/xsd-reference/whiteSpace.md","filePath":"reference/xsd-reference/whiteSpace.md"}'),i={name:"reference/xsd-reference/whiteSpace.md"},u=Object.assign(i,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="label"><xs:simpleType><xs:restriction base="xs:string">
    <xs:whiteSpace value="collapse"/>
    <xs:enumeration value="Tea Shop"/>
  </xs:restriction></xs:simpleType></xs:element>
</xs:schema>`,inputXml:"<label>  Tea   Shop  </label>",inlineResources:{}},s="<label>  Tea   Store  </label>";return(h,e)=>{const o=r("BookExercise");return n(),d("div",null,[e[0]||(e[0]=t("",7)),c(o,{config:a,"alternate-xml":s,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,u as default};
