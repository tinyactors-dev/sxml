import{C as s,o as n,c as d,a2 as t,E as c}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xs:group","description":"","frontmatter":{"title":"xs:group"},"headers":[],"relativePath":"reference/xsd-reference/group.md","filePath":"reference/xsd-reference/group.md"}'),i={name:"reference/xsd-reference/group.md"},h=Object.assign(i,{setup(l){const o={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:group name="PersonName"><xs:sequence>
    <xs:element name="given" type="xs:string"/>
    <xs:element name="family" type="xs:string"/>
  </xs:sequence></xs:group>
  <xs:element name="buyer"><xs:complexType><xs:group ref="PersonName"/></xs:complexType></xs:element>
  <xs:element name="seller"><xs:complexType><xs:group ref="PersonName"/></xs:complexType></xs:element>
</xs:schema>`,inputXml:"<buyer><given>Ada</given><family>Lovelace</family></buyer>",inlineResources:{}},a="<seller><given>Ada</given></seller>";return(m,e)=>{const r=s("BookExercise");return n(),d("div",null,[e[0]||(e[0]=t("",7)),c(r,{config:o,"alternate-xml":a,expanded:""}),e[1]||(e[1]=t("",6))])}}});export{u as __pageData,h as default};
