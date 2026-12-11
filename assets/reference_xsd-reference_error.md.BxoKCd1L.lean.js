import{C as n,o,c as l,a2 as i,E as c,j as r,a as x}from"./chunks/framework.BQHtOixh.js";const u=JSON.parse('{"title":"xs:error","description":"","frontmatter":{"title":"xs:error"},"headers":[],"relativePath":"reference/xsd-reference/error.md","filePath":"reference/xsd-reference/error.md"}'),d={name:"reference/xsd-reference/error.md"},f=Object.assign(d,{setup(p){const t={engine:"xsd",program:`<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="entry">
    <xs:alternative test="@allowed = 'yes'">
      <xs:complexType><xs:simpleContent><xs:extension base="xs:integer">
        <xs:attribute name="allowed" type="xs:string"/>
      </xs:extension></xs:simpleContent></xs:complexType>
    </xs:alternative>
    <xs:alternative type="xs:error"/>
  </xs:element>
</xs:schema>`,inputXml:'<entry allowed="yes">7</entry>',inlineResources:{}},a='<entry allowed="no">7</entry>';return(m,e)=>{const s=n("BookExercise");return o(),l("div",null,[e[0]||(e[0]=i("",7)),c(s,{config:t,"alternate-xml":a,expanded:""}),e[1]||(e[1]=r("p",null,[x("W3C XSD 1.1 Structures · "),r("a",{href:"/reference/standards/xsd-1.1/structures#xsd-error"},"3.16.7.3 xs:error")],-1))])}}});export{u as __pageData,f as default};
