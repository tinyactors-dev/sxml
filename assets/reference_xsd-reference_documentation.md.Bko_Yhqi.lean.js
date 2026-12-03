import{C as d,o as r,c as s,a2 as t,E as i}from"./chunks/framework.BQHtOixh.js";const m=JSON.parse('{"title":"xs:documentation","description":"","frontmatter":{"title":"xs:documentation"},"headers":[],"relativePath":"reference/xsd-reference/documentation.md","filePath":"reference/xsd-reference/documentation.md"}'),c={name:"reference/xsd-reference/documentation.md"},p=Object.assign(c,{setup(l){const a={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="dueDate" type="xs:date">
    <xs:annotation>
      <xs:documentation xml:lang="en">Last day to pay the invoice.</xs:documentation>
    </xs:annotation>
  </xs:element>
</xs:schema>`,inputXml:"<dueDate>2026-12-01</dueDate>",inlineResources:{}},o="<dueDate>2026-12-31</dueDate>";return(h,e)=>{const n=d("BookExercise");return r(),s("div",null,[e[0]||(e[0]=t("",7)),i(n,{config:a,"alternate-xml":o,"alternate-is-valid":"",expanded:""}),e[1]||(e[1]=t("",6))])}}});export{m as __pageData,p as default};
